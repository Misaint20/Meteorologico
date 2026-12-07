#include "telemetry.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "device_config.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "wifi_manager.h"

static const char *TAG = "telemetria";

/* Valor de fábrica de Kconfig: nadie lo cambió todavía. */
#define URL_DE_EJEMPLO "http://192.168.1.100:3000/api/weather"

static char s_cuerpo[512];
static char s_respuesta[96];

static void escribir_numero(char *destino, size_t largo, float valor, int decimales) {
    /* isnan() no cubre inf, y "inf" rompería el JSON. */
    if (!isfinite(valor)) {
        snprintf(destino, largo, "null");
    } else {
        snprintf(destino, largo, "%.*f", decimales, valor);
    }
}

/* Un valor fuera de rango se publica como null en vez de perder la muestra. */
static float acotado(float valor, float minimo, float maximo) {
    if (!isfinite(valor) || valor < minimo || valor > maximo) return NAN;
    return valor;
}

static esp_err_t al_recibir(esp_http_client_event_t *evento) {
    if (evento->event_id == HTTP_EVENT_ON_DATA && evento->data_len > 0) {
        size_t usado = strlen(s_respuesta);
        size_t hueco = sizeof(s_respuesta) - 1 - usado;
        size_t copiar = (size_t)evento->data_len < hueco ? (size_t)evento->data_len : hueco;
        if (copiar > 0) {
            memcpy(s_respuesta + usado, evento->data, copiar);
            s_respuesta[usado + copiar] = '\0';
        }
    }
    return ESP_OK;
}

bool telemetria_configurada(void) {
    return strcmp(cfg_server_url(), URL_DE_EJEMPLO) != 0;
}

esp_err_t telemetria_init(void) {
    if (telemetria_configurada()) {
        ESP_LOGI(TAG, "endpoint %s", cfg_server_url());
    } else {
        ESP_LOGW(TAG, "endpoint de ejemplo %s; configura el servidor en el panel", cfg_server_url());
    }
    return ESP_OK;
}

int telemetria_serializar(const lectura_clima_t *l, char *destino, size_t largo) {
    char temp[16], presion[16], humedad[16], lux[16], radiacion[16], suelo[16], viento[16], racha[16];

    /* Límites de payloadSchema en interfaz/src/features/weather/schema.ts. */
    escribir_numero(temp, sizeof(temp), acotado(l->temperatura_c, -90.0f, 90.0f), 2);
    escribir_numero(presion, sizeof(presion), acotado(l->presion_hpa, 300.0f, 1200.0f), 2);
    escribir_numero(humedad, sizeof(humedad), acotado(l->humedad_pct, 0.0f, 100.0f), 1);
    escribir_numero(lux, sizeof(lux), acotado(l->lux, 0.0f, 200000.0f), 1);
    escribir_numero(radiacion, sizeof(radiacion), acotado(l->radiacion_wm2, 0.0f, 3000.0f), 2);
    escribir_numero(suelo, sizeof(suelo), acotado(l->suelo_pct, 0.0f, 100.0f), 1);
    escribir_numero(viento, sizeof(viento), acotado(l->viento_ms, 0.0f, 150.0f), 2);
    escribir_numero(racha, sizeof(racha), acotado(l->racha_kmh, 0.0f, 150.0f), 2);

    int escrito = snprintf(
        destino, largo,
        "{\"estacion\":\"%s\",\"seq\":%lu,\"uptime\":%lld,\"sensores\":%lu,"
        "\"temp\":%s,\"presion\":%s,\"humedad\":%s,\"lux\":%s,"
        "\"radiacion\":%s,\"suelo\":%s,\"viento\":%s,\"racha\":%s,\"rssi\":%d}",
        CONFIG_ESTACION_ID, (unsigned long)l->secuencia, (long long)l->uptime_s,
        (unsigned long)l->sensores_ok, temp, presion, humedad, lux, radiacion, suelo, viento, racha,
        (int)wifi_rssi());

    if (escrito < 0 || (size_t)escrito >= largo) return -1;
    return escrito;
}

esp_err_t telemetria_enviar(const lectura_clima_t *l) {
    int largo = telemetria_serializar(l, s_cuerpo, sizeof(s_cuerpo));
    if (largo < 0) {
        ESP_LOGE(TAG, "cuerpo JSON no cabe en el buffer");
        return ESP_ERR_INVALID_SIZE;
    }

    s_respuesta[0] = '\0';

    esp_http_client_config_t cfg = {
        .url = cfg_server_url(),
        .method = HTTP_METHOD_POST,
        .timeout_ms = CONFIG_ESTACION_HTTP_TIMEOUT_MS,
        .event_handler = al_recibir,
    };

    esp_http_client_handle_t cliente = esp_http_client_init(&cfg);
    if (!cliente) return ESP_ERR_NO_MEM;

    esp_http_client_set_header(cliente, "Content-Type", "application/json");
    esp_http_client_set_header(cliente, "x-station-key", CONFIG_ESTACION_API_KEY);
    esp_http_client_set_post_field(cliente, s_cuerpo, largo);

    esp_err_t err = esp_http_client_perform(cliente);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "POST falló: %s", esp_err_to_name(err));
        esp_http_client_cleanup(cliente);
        return err;
    }

    int status = esp_http_client_get_status_code(cliente);
    esp_http_client_cleanup(cliente);

    if (status < 200 || status >= 300) {
        ESP_LOGW(TAG, "servidor respondió %d: %s", status, s_respuesta[0] ? s_respuesta : "(sin cuerpo)");

        /* Una sola vez para no llenar el monitor cada 2 s. */
        static bool cuerpo_registrado = false;
        if (!cuerpo_registrado) {
            cuerpo_registrado = true;
            ESP_LOGW(TAG, "cuerpo enviado: %s", s_cuerpo);
        }
        return ESP_ERR_INVALID_RESPONSE;
    }

    return ESP_OK;
}
