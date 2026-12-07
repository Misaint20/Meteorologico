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

#define SUELO_ESPERA_APAGADO_MS 5
#define SUELO_ESPERA_ENCENDIDO_MS 15
#define SUELO_MUESTRAS 4         /* lecturas por punto, separadas en el tiempo */
#define SUELO_MIN_DIFERENCIA 100 /* cuentas entre apagado y alimentado */
#define SUELO_MAX_DISPERSION 60  /* un pin al aire cambia más entre lecturas */

static adc_oneshot_unit_handle_t s_adc = NULL;
static int s_detectado = -1; /* -1 = sin determinar */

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

/* Promedio y dispersión de varias lecturas: un sensor real repite el valor, un
   pin al aire salta de una lectura a otra. */
static esp_err_t leer_promedio(int *promedio, int *dispersion) {
    int suma = 0;
    int minimo = 4096;
    int maximo = 0;

    for (int i = 0; i < SUELO_MUESTRAS; i++) {
        int crudo = 0;
        esp_err_t err = adc_oneshot_read(s_adc, SUELO_ADC_CANAL, &crudo);
        if (err != ESP_OK) return err;
        if (crudo < minimo) minimo = crudo;
        if (crudo > maximo) maximo = crudo;
        suma += crudo;
        vTaskDelay(pdMS_TO_TICKS(1));
    }

    *promedio = suma / SUELO_MUESTRAS;
    *dispersion = maximo - minimo;
    return ESP_OK;
}

float suelo_leer_pct(void) {
    if (!s_adc) return NAN;

    int apagado = 0;
    int ruido_apagado = 0;
    gpio_set_level(SUELO_GPIO_ALIMENTACION, 0);
    vTaskDelay(pdMS_TO_TICKS(SUELO_ESPERA_APAGADO_MS));
    esp_err_t err = leer_promedio(&apagado, &ruido_apagado);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "adc_oneshot_read: %s", esp_err_to_name(err));
        return NAN;
    }

    /* Alimentar solo durante la muestra evita electrólisis del electrodo. */
    int crudo = 0;
    int ruido = 0;
    gpio_set_level(SUELO_GPIO_ALIMENTACION, 1);
    vTaskDelay(pdMS_TO_TICKS(SUELO_ESPERA_ENCENDIDO_MS));
    err = leer_promedio(&crudo, &ruido);
    gpio_set_level(SUELO_GPIO_ALIMENTACION, 0);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "adc_oneshot_read: %s", esp_err_to_name(err));
        return NAN;
    }

    /* Un suelo muy seco satura el ADC: eso es una lectura, no una ausencia. La
       prueba de presencia es que el pin responda a la alimentación y se mantenga
       estable entre lecturas. */
    bool presente = (crudo - apagado) >= SUELO_MIN_DIFERENCIA &&
                    ruido <= SUELO_MAX_DISPERSION && ruido_apagado <= SUELO_MAX_DISPERSION;
    if ((int)presente != s_detectado) {
        s_detectado = (int)presente;
        if (presente) {
            ESP_LOGI(TAG, "sensor detectado (%d en reposo, %d alimentado, ruido %d)",
                     apagado, crudo, ruido);
        } else {
            ESP_LOGW(TAG, "sin sensor: el pin no responde a la alimentación (%d en reposo, "
                          "%d alimentado, ruido %d/%d)",
                     apagado, crudo, ruido_apagado, ruido);
        }
    }
    if (!presente) return NAN;

    const int seco = CONFIG_ESTACION_SUELO_SECO;
    const int mojado = CONFIG_ESTACION_SUELO_MOJADO;
    if (seco <= mojado) return NAN;

    float pct = (float)(seco - crudo) * 100.0f / (float)(seco - mojado);
    return (float)recortar((int)(pct + 0.5f), 0, 100);
}
