#include "anemometer.h"

#include "driver/gpio.h"
#include "esp_attr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

static const char *TAG = "anemometro";

static volatile uint32_t s_pulsos = 0;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

/* Hasta el primer pulso no se puede afirmar que el reed esté conectado. */
static bool s_confirmado = false;

static void IRAM_ATTR isr_pulso(void *arg) {
    (void)arg;
    s_pulsos++;
}

esp_err_t anemometro_init(void) {
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << ANEMOMETRO_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "gpio_config: %s", esp_err_to_name(err));
        return err;
    }

    esp_err_t isr = gpio_install_isr_service(0);
    if (isr != ESP_OK && isr != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "gpio_install_isr_service: %s", esp_err_to_name(isr));
        return isr;
    }

    err = gpio_isr_handler_add(ANEMOMETRO_GPIO, isr_pulso, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "gpio_isr_handler_add: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "listo en GPIO %d", ANEMOMETRO_GPIO);
    return ESP_OK;
}

uint32_t anemometro_pulsos_y_reiniciar(void) {
    uint32_t pulsos = 0;
    taskENTER_CRITICAL(&s_mux);
    pulsos = s_pulsos;
    s_pulsos = 0;
    taskEXIT_CRITICAL(&s_mux);
    if (pulsos > 0) s_confirmado = true;
    return pulsos;
}

bool anemometro_confirmado(void) {
    return s_confirmado;
}
