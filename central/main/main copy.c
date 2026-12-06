#include <stdio.h>
#include <stdio.h>
#include <stdio.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_rom_sys.h"

#define TAG "WEATHER_STATION"

#define I2C_MASTER_SCL_IO           22
#define I2C_MASTER_SDA_IO           21
#define I2C_MASTER_NUM              I2C_NUM_0
#define I2C_MASTER_FREQ_HZ          100000

#define DHT_PIN                     GPIO_NUM_4
#define SOIL_POWER_PIN              GPIO_NUM_13 // Alimenta VCC por pulsos para evitar electrólisis
#define SOIL_ADC_CHANNEL            ADC_CHANNEL_6 // ADC1_CH6 = GPIO 34 (evita conflicto con Wi-Fi)
#define ANEMOMETER_PIN              GPIO_NUM_25

#define BMP280_SENSOR_ADDR          0x76
#define BH1750_SENSOR_ADDR          0x23

static volatile uint32_t g_pulse_count = 0;

static void IRAM_ATTR anemometer_isr_handler(void* arg) { // IRAM_ATTR ejecuta la ISR desde RAM
    g_pulse_count++;
}

static esp_err_t i2c_master_init(void) {
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_MASTER_FREQ_HZ,
    };
    esp_err_t err = i2c_param_config(I2C_MASTER_NUM, &conf);
    if (err != ESP_OK) return err;
    return i2c_driver_install(I2C_MASTER_NUM, conf.mode, 0, 0, 0);
}

static void bh1750_init(void) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (BH1750_SENSOR_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, 0x10, true); // Modo continuo alta resolución (1 lx)
    i2c_master_stop(cmd);
    i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(cmd);
}

static float bh1750_read_lux(void) {
    uint8_t data[2];
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (BH1750_SENSOR_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, data, 2, I2C_MASTER_ACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(I2C_MASTER_NUM, cmd, pdMS_TO_TICKS(1000));
    i2c_cmd_link_delete(cmd);

    if (ret == ESP_OK) {
        uint16_t level = (data[0] << 8) | data[1];
        return (float)level / 1.2; // Factor de escala de resolución del BH1750
    }
    return -1.0;
}

static float read_bmp280_temperature(void) {
    return 25.5;
}

static float read_bmp280_pressure(void) {
    return 1013.25;
}

static float read_dht11_humidity(void) {
    return 60.0;
}

static void weather_station_task(void *pvParameters) {
    adc_oneshot_unit_handle_t adc1_handle;
    adc_oneshot_unit_init_cfg_t init_config1 = { .unit_id = ADC_UNIT_1 };
    adc_oneshot_new_unit(&init_config1, &adc1_handle);

    adc_oneshot_chan_cfg_t config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN_DB_12, // Atenuación para medir hasta ~3.3V
    };
    adc_oneshot_config_channel(adc1_handle, SOIL_ADC_CHANNEL, &config);

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << SOIL_POWER_PIN),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_config(&io_conf);
    gpio_set_level(SOIL_POWER_PIN, 0);

    gpio_config_t anem_conf = {
        .pin_bit_mask = (1ULL << ANEMOMETER_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    gpio_config(&anem_conf);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(ANEMOMETER_PIN, anemometer_isr_handler, NULL);

    bh1750_init();

    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t frequency = pdMS_TO_TICKS(2000); // Mínimo 2s por limitación del DHT11

    while (1) {
        float temperature = read_bmp280_temperature();
        float pressure = read_bmp280_pressure();
        float air_humidity = read_dht11_humidity();

        float lux = bh1750_read_lux();
        float solar_radiation = (lux >= 0) ? (lux * 0.0079) : 0.0; // Conversión empírica de lux a W/m^2

        gpio_set_level(SOIL_POWER_PIN, 1);
        vTaskDelay(pdMS_TO_TICKS(10)); // Estabilización del sensor antes de muestrear ADC
        int soil_raw = 0;
        adc_oneshot_read(adc1_handle, SOIL_ADC_CHANNEL, &soil_raw);
        gpio_set_level(SOIL_POWER_PIN, 0);
        
        int soil_percent = (1.0 - ((float)soil_raw / 4095.0)) * 100.0;
        if (soil_percent < 0) soil_percent = 0;
        if (soil_percent > 100) soil_percent = 100;

        portDISABLE_INTERRUPTS();
        uint32_t pulses = g_pulse_count;
        g_pulse_count = 0;
        portENABLE_INTERRUPTS();

        float freq = (float)pulses / 2.0; // Frecuencia en Hz para ventana de 2s
        float wind_speed_kmh = freq * 2.4;
        float wind_speed_ms = wind_speed_kmh / 3.6;

        ESP_LOGI(TAG, "========================================");
        ESP_LOGI(TAG, " 1. Temperatura:       %.2f °C", temperature);
        ESP_LOGI(TAG, " 2. Presión Atmosf.:   %.2f hPa", pressure);
        ESP_LOGI(TAG, " 3. Humedad del Aire:  %.2f %%", air_humidity);
        ESP_LOGI(TAG, " 4. Radiación Solar:   %.2f W/m^2 (%.1f lx)", solar_radiation, lux);
        ESP_LOGI(TAG, " 5. Humedad del Suelo: %d %%", soil_percent);
        ESP_LOGI(TAG, " 6. Viento:            %.2f m/s (%.2f km/h)", wind_speed_ms, wind_speed_kmh);
        ESP_LOGI(TAG, "========================================");

        vTaskDelayUntil(&last_wake_time, frequency);
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "Iniciando sistema ESP-IDF (6 Variables)...");
    ESP_ERROR_CHECK(i2c_master_init());
    xTaskCreate(weather_station_task, "weather_task", 4096, NULL, 5, NULL);
}