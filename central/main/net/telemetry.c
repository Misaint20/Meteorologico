#include "telemetry.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "esp_http_client.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "wifi_manager.h"

static const char *TAG = "telemetria";

static char s_cuerpo[512];

static void escribir_numero(char *destino, size_t largo, float valor, int decimales) {
    if (isnan(valor)) {
        snprintf(destino, largo, "null");
    } else {
        snprintf(destino, largo, "%.*f", decimales, valor);
    }
}

esp_err_t telemetria_init(void) {
    ESP_LOGI(TAG, "endpoint %s", CONFIG_ESTACION_SERVER_URL);
    return ESP_OK;
}

int telemetria_serializar(const lectura_clima_t *l, char *destino, size_t largo) {
    char temp[16], presion[16], humedad[16], lux[16], radiacion[16], suelo[16], viento[16], racha[16];

    escribir_numero(temp, sizeof(temp), l->temperatura_c, 2);
    escribir_numero(presion, sizeof(presion), l->presion_hpa, 2);
    escribir_numero(humedad, sizeof(humedad), l->humedad_pct, 1);
    escribir_numero(lux, sizeof(lux), l->lux, 1);
    escribir_numero(radiacion, sizeof(radiacion), l->radiacion_wm2, 2);
    escribir_numero(suelo, sizeof(suelo), l->suelo_pct, 1);
    escribir_numero(viento, sizeof(viento), l->viento_ms, 2);
    escribir_numero(racha, sizeof(racha), l->racha_kmh, 2);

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

    esp_http_client_config_t cfg = {
        .url = CONFIG_ESTACION_SERVER_URL,
        .method = HTTP_METHOD_POST,
        .timeout_ms = CONFIG_ESTACION_HTTP_TIMEOUT_MS,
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
        ESP_LOGW(TAG, "servidor respondió %d", status);
        return ESP_ERR_INVALID_RESPONSE;
    }

    return ESP_OK;
}
