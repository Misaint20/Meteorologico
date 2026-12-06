#include "soil.h"

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "suelo";

#define SUELO_ADC_CANAL ADC_CHANNEL_6 /* ADC1_CH6 = GPIO 34, fuera del rango Wi-Fi */
#define SUELO_GPIO_ALIMENTACION 13

static adc_oneshot_unit_handle_t s_adc = NULL;

static int recortar(int v, int min, int max) {
    if (v < min) return min;
    if (v > max) return max;
    return v;
}

esp_err_t suelo_init(void) {
    adc_oneshot_unit_init_cfg_t cfg_unidad = {.unit_id = ADC_UNIT_1};
    esp_err_t err = adc_oneshot_new_unit(&cfg_unidad, &s_adc);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "adc_oneshot_new_unit: %s", esp_err_to_name(err));
        return err;
    }

    adc_oneshot_chan_cfg_t cfg_canal = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN_DB_12,
    };
    err = adc_oneshot_config_channel(s_adc, SUELO_ADC_CANAL, &cfg_canal);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "adc_oneshot_config_channel: %s", esp_err_to_name(err));
        return err;
    }

    gpio_config_t cfg_gpio = {
        .pin_bit_mask = 1ULL << SUELO_GPIO_ALIMENTACION,
        .mode = GPIO_MODE_OUTPUT,
    };
    err = gpio_config(&cfg_gpio);
    if (err != ESP_OK) return err;
    gpio_set_level(SUELO_GPIO_ALIMENTACION, 0);

    ESP_LOGI(TAG, "listo (ADC1_CH6 / GPIO 34)");
    return ESP_OK;
}

float suelo_leer_pct(void) {
    /* Alimentar solo durante la muestra evita electrólisis del electrodo. */
    gpio_set_level(SUELO_GPIO_ALIMENTACION, 1);
    vTaskDelay(pdMS_TO_TICKS(10));

    int crudo = 0;
    esp_err_t err = adc_oneshot_read(s_adc, SUELO_ADC_CANAL, &crudo);
    gpio_set_level(SUELO_GPIO_ALIMENTACION, 0);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "adc_oneshot_read: %s", esp_err_to_name(err));
        return NAN;
    }

    const int seco = CONFIG_ESTACION_SUELO_SECO;
    const int mojado = CONFIG_ESTACION_SUELO_MOJADO;
    if (seco <= mojado) return NAN;

    float pct = (float)(seco - crudo) * 100.0f / (float)(seco - mojado);
    return (float)recortar((int)(pct + 0.5f), 0, 100);
}
