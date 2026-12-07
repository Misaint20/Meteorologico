#include <math.h>
#include <stdio.h>
#include <string.h>

#include "anemometer.h"
#include "app_state.h"
#include "bh1750.h"
#include "bmp280.h"
#include "device_config.h"
#include "dht11.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "http_server.h"
#include "i2c_bus.h"
#include "sdkconfig.h"
#include "soil.h"
#include "telemetry.h"
#include "weather_types.h"
#include "wifi_manager.h"

static const char *TAG = "estacion";

#define PERIODO_MUESTREO_MS 2000
#define REINTENTO_ENVIO_MS 500
#define FALLOS_ANTES_DE_ESPERAR 3
#define ESPERA_TRAS_FALLOS_MS 30000
#define VENTANA_RACHA 5
#define CONVERSION_KMH_POR_HZ 2.4f
#define LUX_A_WM2 0.0079f

static lectura_clima_t s_lectura;
static SemaphoreHandle_t s_candado;
static TaskHandle_t s_tarea_envio;

/* Últimas velocidades para la racha: solo las toca la tarea de muestreo. */
static float s_historial_viento[VENTANA_RACHA];
static int s_indice_viento;
static int s_muestras_viento;
static bool s_anemometro_avisado;

/* Estado de los dos sensores que necesitan arranque por I2C. */
static bool s_bmp_ok;
static bool s_bh_ok;

void app_state_guardar(const lectura_clima_t *lectura) {
    xSemaphoreTake(s_candado, portMAX_DELAY);
    s_lectura = *lectura;
    xSemaphoreGive(s_candado);
}

void app_state_copiar(lectura_clima_t *destino) {
    xSemaphoreTake(s_candado, portMAX_DELAY);
    *destino = s_lectura;
    xSemaphoreGive(s_candado);
}

static float calcular_racha(float nueva) {
    s_historial_viento[s_indice_viento] = nueva;
    s_indice_viento = (s_indice_viento + 1) % VENTANA_RACHA;
    if (s_muestras_viento < VENTANA_RACHA) s_muestras_viento++;

    float maxima = 0.0f;
    for (int i = 0; i < s_muestras_viento; i++) {
        if (s_historial_viento[i] > maxima) maxima = s_historial_viento[i];
    }
    return maxima;
}

/* Se pregunta a cada sensor por su dirección: si contesta (ACK) se arranca, así
   que uno conectado con la placa encendida se detecta en la muestra siguiente. */
static void sondear_faltantes(void) {
    if (!s_bmp_ok && i2c_bus_detectar(BMP280_DIRECCION) && bmp280_init() == ESP_OK) {
        s_bmp_ok = true;
    }
    if (!s_bh_ok && i2c_bus_detectar(BH1750_DIRECCION) && bh1750_init() == ESP_OK) {
        s_bh_ok = true;
    }
}

static void tarea_muestreo(void *arg) {
    (void)arg;

    ESP_ERROR_CHECK_WITHOUT_ABORT(i2c_bus_init());

    s_bmp_ok = bmp280_init() == ESP_OK;
    if (!s_bmp_ok) ESP_LOGW(TAG, "BMP280 no disponible");
    if (dht11_init() != ESP_OK) ESP_LOGW(TAG, "DHT11 no disponible");
    s_bh_ok = bh1750_init() == ESP_OK;
    if (!s_bh_ok) ESP_LOGW(TAG, "BH1750 no disponible");
    if (suelo_init() != ESP_OK) ESP_LOGW(TAG, "sensor de suelo no disponible");
    if (anemometro_init() != ESP_OK) ESP_LOGW(TAG, "anemómetro no disponible");

    TickType_t ultimo = xTaskGetTickCount();

    for (;;) {
        sondear_faltantes();

        lectura_clima_t anterior;
        app_state_copiar(&anterior);

        lectura_clima_t l = LECTURA_VACIA();
        l.secuencia = anterior.secuencia + 1;
        l.uptime_s = esp_timer_get_time() / 1000000;

        float temperatura = NAN;
        float presion = NAN;
        if (bmp280_leer(&temperatura, &presion) == ESP_OK) {
            l.temperatura_c = temperatura;
            l.presion_hpa = presion;
            lectura_marcar(&l, SENSOR_BMP280);
        }
        s_bmp_ok = lectura_tiene(&l, SENSOR_BMP280);

        float humedad = NAN;
        float temperatura_dht = NAN;
        if (dht11_leer(&humedad, &temperatura_dht) == ESP_OK) {
            l.humedad_pct = humedad;
            lectura_marcar(&l, SENSOR_DHT11);
            /* El BMP280 es más preciso; el DHT11 solo cubre el hueco si falla. */
            if (!lectura_tiene(&l, SENSOR_BMP280)) l.temperatura_c = temperatura_dht;
        }

        float lux = bh1750_leer_lux();
        if (!isnan(lux)) {
            l.lux = lux;
            l.radiacion_wm2 = lux * LUX_A_WM2;
            lectura_marcar(&l, SENSOR_BH1750);
        }
        s_bh_ok = lectura_tiene(&l, SENSOR_BH1750);

        float suelo = suelo_leer_pct();
        if (!isnan(suelo)) {
            l.suelo_pct = suelo;
            lectura_marcar(&l, SENSOR_SUELO);
        }

        uint32_t pulsos = anemometro_pulsos_y_reiniciar();
        /* Sin pulsos no hay forma de saber si el reed está conectado. */
        if (anemometro_confirmado()) {
            if (!s_anemometro_avisado) {
                ESP_LOGI(TAG, "anemómetro confirmado con el primer pulso");
                s_anemometro_avisado = true;
            }
            float segundos = (float)PERIODO_MUESTREO_MS / 1000.0f;
            float hz = (float)pulsos / 2.0f / segundos;
            l.viento_kmh = hz * CONVERSION_KMH_POR_HZ;
            l.viento_ms = l.viento_kmh / 3.6f;
            l.racha_kmh = calcular_racha(l.viento_kmh);
            lectura_marcar(&l, SENSOR_ANEMOMETRO);
        }

        app_state_guardar(&l);
        xTaskNotifyGive(s_tarea_envio);

        vTaskDelayUntil(&ultimo, pdMS_TO_TICKS(PERIODO_MUESTREO_MS));
    }
}

static void tarea_envio(void *arg) {
    (void)arg;
    bool enviado_alguna_vez = false;
    int fallos = 0;
    TickType_t ultimo_intento = 0;
    char url_vista[128] = "";

    for (;;) {
        if (ulTaskNotifyTake(pdTRUE, portMAX_DELAY) == 0) continue;

        if (!wifi_conectado() || !telemetria_configurada()) continue;

        /* Si cambian el servidor desde el panel se reintenta de inmediato. */
        if (strcmp(cfg_server_url(), url_vista) != 0) {
            strlcpy(url_vista, cfg_server_url(), sizeof(url_vista));
            fallos = 0;
        }

        /* Con el servidor caído se espacian los intentos en vez de martillearlo. */
        if (fallos >= FALLOS_ANTES_DE_ESPERAR &&
            (xTaskGetTickCount() - ultimo_intento) < pdMS_TO_TICKS(ESPERA_TRAS_FALLOS_MS)) {
            continue;
        }

        lectura_clima_t copia;
        app_state_copiar(&copia);
        ultimo_intento = xTaskGetTickCount();

        esp_err_t err = telemetria_enviar(&copia);
        if (err != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(REINTENTO_ENVIO_MS));
            err = telemetria_enviar(&copia);
        }

        if (err != ESP_OK) {
            if (++fallos == FALLOS_ANTES_DE_ESPERAR) {
                ESP_LOGW(TAG, "servidor de telemetría sin respuesta; reintento cada %d s",
                         ESPERA_TRAS_FALLOS_MS / 1000);
            }
            continue;
        }

        if (fallos >= FALLOS_ANTES_DE_ESPERAR) ESP_LOGI(TAG, "telemetría restablecida");
        fallos = 0;
        if (!enviado_alguna_vez) {
            ESP_LOGI(TAG, "primera telemetría publicada");
            enviado_alguna_vez = true;
        }
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "estación \"%s\" arrancando", CONFIG_ESTACION_ID);

    s_candado = xSemaphoreCreateMutex();
    if (!s_candado) {
        ESP_LOGE(TAG, "sin memoria para el mutex de lectura");
        return;
    }

    if (cfg_init() != ESP_OK) ESP_LOGE(TAG, "configuración no persistente");
    if (wifi_conectar() != ESP_OK) ESP_LOGE(TAG, "no se pudo iniciar Wi-Fi");

    telemetria_init();
    if (http_server_iniciar() != ESP_OK) ESP_LOGE(TAG, "panel web no disponible");

    xTaskCreate(tarea_envio, "envio", 6144, NULL, 5, &s_tarea_envio);
    xTaskCreate(tarea_muestreo, "muestreo", 4096, NULL, 6, NULL);
}
