#include "device_config.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_mac.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

static const char *TAG = "config";

#define NVS_NAMESPACE "meteo"
#define CLAVE_SSID "ssid"
#define CLAVE_PASS "pass"
#define CLAVE_AP "ap"
#define CLAVE_SERVIDOR "serv"

#define SSID_MAX 33
#define PASS_MAX 65
#define URL_MAX 128

static char s_ssid[SSID_MAX];
static char s_password[PASS_MAX];
static char s_ap_ssid[SSID_MAX];
static char s_server_url[URL_MAX];
static bool s_ap_activo = true;

static void cargar_valor(nvs_handle_t handle, const char *clave, char *destino, size_t largo) {
    size_t tamano = largo;
    if (nvs_get_str(handle, clave, destino, &tamano) != ESP_OK) {
        destino[0] = '\0';
    }
}

static void construir_ap_ssid(void) {
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf(s_ap_ssid, sizeof(s_ap_ssid), "%s-%02X%02X", CONFIG_ESTACION_AP_PREFIJO, mac[4], mac[5]);
}

esp_err_t cfg_init(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS incompatible, borrando partición");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_flash_init: %s", esp_err_to_name(err));
        return err;
    }

    construir_ap_ssid();

    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK) {
        strlcpy(s_ssid, CONFIG_ESTACION_WIFI_SSID, sizeof(s_ssid));
        strlcpy(s_password, CONFIG_ESTACION_WIFI_PASSWORD, sizeof(s_password));
        strlcpy(s_server_url, CONFIG_ESTACION_SERVER_URL, sizeof(s_server_url));
        s_ap_activo = CONFIG_ESTACION_AP_ACTIVO;
        ESP_LOGI(TAG, "sin ajustes guardados, usando valores de fábrica");
        return ESP_OK;
    }

    cargar_valor(handle, CLAVE_SSID, s_ssid, sizeof(s_ssid));
    cargar_valor(handle, CLAVE_PASS, s_password, sizeof(s_password));
    cargar_valor(handle, CLAVE_SERVIDOR, s_server_url, sizeof(s_server_url));

    uint8_t ap = 0;
    s_ap_activo = (nvs_get_u8(handle, CLAVE_AP, &ap) == ESP_OK) ? ap != 0 : (bool)CONFIG_ESTACION_AP_ACTIVO;

    nvs_close(handle);

    if (s_ssid[0] == '\0') strlcpy(s_ssid, CONFIG_ESTACION_WIFI_SSID, sizeof(s_ssid));
    if (s_password[0] == '\0') strlcpy(s_password, CONFIG_ESTACION_WIFI_PASSWORD, sizeof(s_password));
    if (s_server_url[0] == '\0') strlcpy(s_server_url, CONFIG_ESTACION_SERVER_URL, sizeof(s_server_url));

    ESP_LOGI(TAG, "red guardada \"%s\", servidor %s, panel AP %s", s_ssid, s_server_url,
             s_ap_activo ? "activo" : "inactivo");
    return ESP_OK;
}

const char *cfg_wifi_ssid(void) {
    return s_ssid;
}

const char *cfg_wifi_password(void) {
    return s_password;
}

bool cfg_wifi_configurada(void) {
    /* "TU_SSID" es el valor por defecto de Kconfig: nadie lo cambió todavía. */
    return s_ssid[0] != '\0' && strcmp(s_ssid, "TU_SSID") != 0;
}

esp_err_t cfg_guardar_wifi(const char *ssid, const char *password) {
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;

    err = nvs_set_str(handle, CLAVE_SSID, ssid);
    if (err == ESP_OK) err = nvs_set_str(handle, CLAVE_PASS, password);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);

    if (err == ESP_OK) {
        strlcpy(s_ssid, ssid, sizeof(s_ssid));
        strlcpy(s_password, password, sizeof(s_password));
        ESP_LOGI(TAG, "credenciales guardadas para \"%s\"", ssid);
    } else {
        ESP_LOGE(TAG, "no se pudo guardar: %s", esp_err_to_name(err));
    }
    return err;
}

const char *cfg_server_url(void) {
    return s_server_url;
}

esp_err_t cfg_guardar_servidor(const char *url) {
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;

    err = nvs_set_str(handle, CLAVE_SERVIDOR, url);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);

    if (err == ESP_OK) {
        strlcpy(s_server_url, url, sizeof(s_server_url));
        ESP_LOGI(TAG, "servidor de telemetría guardado: %s", s_server_url);
    } else {
        ESP_LOGE(TAG, "no se pudo guardar el servidor: %s", esp_err_to_name(err));
    }
    return err;
}

bool cfg_ap_activo(void) {
    return s_ap_activo;
}

esp_err_t cfg_guardar_ap(bool activo) {
    nvs_handle_t handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;

    err = nvs_set_u8(handle, CLAVE_AP, activo ? 1 : 0);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);

    if (err == ESP_OK) s_ap_activo = activo;
    return err;
}

const char *cfg_ap_ssid(void) {
    return s_ap_ssid;
}

const char *cfg_ap_password(void) {
    return CONFIG_ESTACION_AP_PASSWORD;
}
