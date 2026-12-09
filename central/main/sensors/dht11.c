#include "dht11.h"

#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "dht11";

/* La trama es sensible al jitter: con las interrupciones enmascaradas el
 * scheduler y el Wi-Fi no alargan la medida de los pulsos de 26-70 us. */
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

/* Un DHT11 real contesta casi siempre; se reintenta antes de darlo por perdido. */
#define DHT11_INTENTOS 3
#define DHT11_REPOSO_MS 20

/* La hoja de datos pide 20-40 us en alto antes de soltar la línea. */
#define DHT11_IMPULSO_ALTO_US 30

/* El aviso se repite ~1 vez por minuto, no cada 2 s. */
#define DHT11_FALLOS_ENTRE_AVISOS 30
static uint32_t s_fallos_seguidos;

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
    /* Sin esto el sensor no se distingue de un pin al aire hasta la primera lectura. */
    gpio_set_pull_mode(DHT11_GPIO, GPIO_PULLUP_ONLY);
    ESP_LOGI(TAG, "listo en GPIO %d", DHT11_GPIO);
    return ESP_OK;
}

static esp_err_t esperar_nivel(int nivel, uint32_t timeout_us) {
    int64_t limite = esp_timer_get_time() + timeout_us;
    while (gpio_get_level(DHT11_GPIO) != nivel) {
        if (esp_timer_get_time() > limite) return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}

/* Pulso de arranque y trama completa; el sensor ya respondió antes. */
static esp_err_t leer_trama(uint8_t datos[5]) {
    gpio_set_level(DHT11_GPIO, 0);
    gpio_set_direction(DHT11_GPIO, GPIO_MODE_OUTPUT);
    gpio_set_level(DHT11_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    gpio_set_level(DHT11_GPIO, 1);
    esp_rom_delay_us(DHT11_IMPULSO_ALTO_US);
    gpio_set_direction(DHT11_GPIO, GPIO_MODE_INPUT);
    gpio_set_pull_mode(DHT11_GPIO, GPIO_PULLUP_ONLY);

    esp_err_t estado = ESP_OK;

    /* Respuesta (80/80 us) y los 40 bits: nada de delays dentro de la sección
     * crítica, solo sondeo del pin y marcas de tiempo. */
    portENTER_CRITICAL(&s_mux);
    if (esperar_nivel(0, 120) != ESP_OK) {
        estado = ESP_ERR_TIMEOUT;
    } else if (esperar_nivel(1, 120) != ESP_OK) {
        estado = ESP_ERR_TIMEOUT;
    } else if (esperar_nivel(0, 120) != ESP_OK) {
        estado = ESP_ERR_TIMEOUT;
    } else {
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
    }
    portEXIT_CRITICAL(&s_mux);

    return estado;
}

esp_err_t dht11_leer(float *humedad_pct, float *temperatura_c) {
    esp_err_t estado = ESP_ERR_TIMEOUT;

    for (int intento = 0; intento < DHT11_INTENTOS; intento++) {
        uint8_t datos[5] = {0};
        estado = leer_trama(datos);
        if (estado != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(DHT11_REPOSO_MS));
            continue;
        }

        uint8_t suma = (uint8_t)(datos[0] + datos[1] + datos[2] + datos[3]);
        if (suma != datos[4]) {
            estado = ESP_ERR_INVALID_CRC;
            continue;
        }

        if (s_fallos_seguidos > 0) {
            s_fallos_seguidos = 0;
            ESP_LOGI(TAG, "conectado: %.1f %% de humedad", datos[0] + datos[1] * 0.1f);
        }

        *humedad_pct = (float)datos[0] + (float)datos[1] * 0.1f;
        *temperatura_c = (float)(datos[2] & 0x7F) + (float)datos[3] * 0.1f;
        if (datos[2] & 0x80) *temperatura_c = -*temperatura_c;
        return ESP_OK;
    }

    s_fallos_seguidos++;
    if (s_fallos_seguidos == 1 || s_fallos_seguidos % DHT11_FALLOS_ENTRE_AVISOS == 0) {
        ESP_LOGW(TAG, "sin respuesta en GPIO %d (%s) tras %lu fallos: revisa alimentación, "
                      "pull-up y el pin de datos",
                 DHT11_GPIO, esp_err_to_name(estado), (unsigned long)s_fallos_seguidos);
    }
    return estado;
}
