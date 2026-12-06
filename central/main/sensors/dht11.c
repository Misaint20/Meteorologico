#include "dht11.h"

#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "dht11";

/* La trama es sensible a jitter: la sección crítica evita que el scheduler
 * alargue la medida de los pulsos de 26-70 us. */
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

esp_err_t dht11_init(void) {
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << DHT11_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "gpio_config: %s", esp_err_to_name(err));
        return err;
    }
    ESP_LOGI(TAG, "listo en GPIO %d", DHT11_GPIO);
    return ESP_OK;
}

static esp_err_t esperar_nivel(int nivel, uint32_t timeout_us) {
    int64_t limite = esp_timer_get_time() + timeout_us;
    while (gpio_get_level(DHT11_GPIO) != nivel) {
        if (esp_timer_get_time() > limite) return ESP_ERR_TIMEOUT;
        esp_rom_delay_us(1);
    }
    return ESP_OK;
}

esp_err_t dht11_leer(float *humedad_pct, float *temperatura_c) {
    uint8_t datos[5] = {0};

    gpio_set_level(DHT11_GPIO, 1);
    gpio_set_direction(DHT11_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(DHT11_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(DHT11_GPIO, 1);
    gpio_set_direction(DHT11_GPIO, GPIO_MODE_INPUT);
    gpio_set_pull_mode(DHT11_GPIO, GPIO_PULLUP_ONLY);

    if (esperar_nivel(0, 120) != ESP_OK) return ESP_ERR_TIMEOUT;
    if (esperar_nivel(1, 120) != ESP_OK) return ESP_ERR_TIMEOUT;
    if (esperar_nivel(0, 120) != ESP_OK) return ESP_ERR_TIMEOUT;

    esp_err_t estado = ESP_OK;
    portENTER_CRITICAL(&s_mux);
    for (int i = 0; i < 40; i++) {
        if (esperar_nivel(1, 80) != ESP_OK) {
            estado = ESP_ERR_TIMEOUT;
            break;
        }
        int64_t inicio = esp_timer_get_time();
        if (esperar_nivel(0, 100) != ESP_OK) {
            estado = ESP_ERR_TIMEOUT;
            break;
        }
        int64_t duracion = esp_timer_get_time() - inicio;
        datos[i / 8] <<= 1;
        if (duracion > 45) datos[i / 8] |= 1;
    }
    portEXIT_CRITICAL(&s_mux);

    if (estado != ESP_OK) return estado;

    uint8_t suma = (uint8_t)(datos[0] + datos[1] + datos[2] + datos[3]);
    if (suma != datos[4]) {
        ESP_LOGW(TAG, "checksum 0x%02X != 0x%02X", suma, datos[4]);
        return ESP_ERR_INVALID_CRC;
    }

    *humedad_pct = (float)datos[0] + (float)datos[1] * 0.1f;
    *temperatura_c = (float)(datos[2] & 0x7F) + (float)datos[3] * 0.1f;
    if (datos[2] & 0x80) *temperatura_c = -*temperatura_c;
    return ESP_OK;
}
