#include "wifi_manager.h"

#include <string.h>

#include "device_config.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/timers.h"

static const char *TAG = "wifi";

#define BIT_CONECTADO BIT0
#define MAX_REINTENTOS 8

static EventGroupHandle_t s_eventos = NULL;
static TimerHandle_t s_timer_reintento = NULL;
static esp_netif_t *s_netif_ap = NULL;
static volatile int s_reintentos = 0;
static volatile bool s_conectado = false;
static bool s_iniciado = false;

static void programar_reintento(void) {
    int intento = ++s_reintentos;
    if (intento > MAX_REINTENTOS) {
        ESP_LOGE(TAG, "sin conexión tras %d intentos, backoff máximo", MAX_REINTENTOS);
        intento = MAX_REINTENTOS;
    }
    uint32_t espera_ms = 1000u << (intento - 1);
    if (espera_ms > 60000u) espera_ms = 60000u;
    ESP_LOGW(TAG, "reintento %d en %ums", intento, espera_ms);
    if (s_timer_reintento) xTimerStart(s_timer_reintento, 0);
}

static void al_expirar_reintento(TimerHandle_t timer) {
    (void)timer;
    esp_wifi_connect();
}

static void manejador_eventos(void *arg, esp_event_base_t base, int32_t id, void *datos) {
    (void)arg;

    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
        return;
    }

    if (base == WIFI_EVENT && id == WIFI_EVENT_AP_START) {
        ESP_LOGI(TAG, "punto de acceso \"%s\" disponible en 192.168.4.1", cfg_ap_ssid());
        return;
    }

    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *evento = (wifi_event_sta_disconnected_t *)datos;
        s_conectado = false;
        xEventGroupClearBits(s_eventos, BIT_CONECTADO);
        ESP_LOGW(TAG, "desconectado (razón %d)", evento ? evento->reason : -1);
        programar_reintento();
        return;
    }

    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *evento = (ip_event_got_ip_t *)datos;
        char ip[16] = {0};
        esp_ip4addr_ntoa(&evento->ip_info.ip, ip, sizeof(ip));
        s_conectado = true;
        s_reintentos = 0;
        xEventGroupSetBits(s_eventos, BIT_CONECTADO);
        ESP_LOGI(TAG, "conectado a \"%s\" con IP %s", cfg_wifi_ssid(), ip);
    }
}

static void configurar_ap(wifi_config_t *ap) {
    memset(ap, 0, sizeof(*ap));
    const char *clave = cfg_ap_password();

    strlcpy((char *)ap->ap.ssid, cfg_ap_ssid(), sizeof(ap->ap.ssid));
    ap->ap.ssid_len = (uint8_t)strlen(cfg_ap_ssid());
    ap->ap.channel = 1;
    ap->ap.max_connection = 4;

    if (strlen(clave) >= 8) {
        strlcpy((char *)ap->ap.password, clave, sizeof(ap->ap.password));
        ap->ap.authmode = WIFI_AUTH_WPA2_PSK;
    } else {
        ap->ap.authmode = WIFI_AUTH_OPEN;
    }
}

static void aplicar_configuracion_sta(void) {
    wifi_config_t sta = {0};
    strlcpy((char *)sta.sta.ssid, cfg_wifi_ssid(), sizeof(sta.sta.ssid));
    strlcpy((char *)sta.sta.password, cfg_wifi_password(), sizeof(sta.sta.password));
    sta.sta.threshold.authmode = WIFI_AUTH_OPEN;
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta));
}

esp_err_t wifi_conectar(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    if (!s_netif_ap) s_netif_ap = esp_netif_create_default_wifi_ap();

    if (!s_eventos) s_eventos = xEventGroupCreate();
    if (!s_timer_reintento) {
        s_timer_reintento = xTimerCreate("wifi_retry", pdMS_TO_TICKS(1000), pdFALSE, NULL, al_expirar_reintento);
        if (!s_timer_reintento) return ESP_ERR_NO_MEM;
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, manejador_eventos, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, manejador_eventos, NULL, NULL));

    wifi_config_t ap;
    configurar_ap(&ap);

    ESP_ERROR_CHECK(esp_wifi_set_mode(cfg_ap_activo() ? WIFI_MODE_APSTA : WIFI_MODE_STA));
    aplicar_configuracion_sta();
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());

    s_iniciado = true;
    ESP_LOGI(TAG, "conectando a \"%s\"", cfg_wifi_ssid());
    return ESP_OK;
}

bool wifi_conectado(void) {
    return s_conectado;
}

int8_t wifi_rssi(void) {
    if (!s_conectado) return 0;
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) != ESP_OK) return 0;
    return ap.rssi;
}

void wifi_ssid_actual(char *destino, size_t largo) {
    destino[0] = '\0';
    if (!s_conectado) return;
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) != ESP_OK) return;
    strlcpy(destino, (const char *)ap.ssid, largo);
}

void wifi_ip_actual(char *destino, size_t largo) {
    destino[0] = '\0';
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (!netif) return;

    esp_netif_ip_info_t info;
    if (esp_netif_get_ip_info(netif, &info) != ESP_OK || info.ip.addr == 0) return;
    esp_ip4addr_ntoa(&info.ip, destino, (int)largo);
}

esp_err_t wifi_aplicar_ap(bool activo) {
    if (!s_iniciado) return ESP_ERR_INVALID_STATE;

    wifi_config_t ap;
    configurar_ap(&ap);

    esp_err_t err = esp_wifi_set_mode(activo ? WIFI_MODE_APSTA : WIFI_MODE_STA);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_mode: %s", esp_err_to_name(err));
        return err;
    }

    if (activo) {
        err = esp_wifi_set_config(WIFI_IF_AP, &ap);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "esp_wifi_set_config(AP): %s", esp_err_to_name(err));
            return err;
        }
    }

    if (!s_conectado) esp_wifi_connect();
    ESP_LOGI(TAG, "punto de acceso %s", activo ? "activado" : "desactivado");
    return ESP_OK;
}

esp_err_t wifi_reconectar(void) {
    if (!s_iniciado) return ESP_ERR_INVALID_STATE;

    s_reintentos = 0;
    esp_wifi_disconnect();
    aplicar_configuracion_sta();
    esp_err_t err = esp_wifi_connect();
    ESP_LOGI(TAG, "reaplicando red \"%s\" (%s)", cfg_wifi_ssid(), esp_err_to_name(err));
    return err;
}

uint16_t wifi_escanear(wifi_ap_record_t *lista, uint16_t maximo) {
    if (!s_iniciado) return 0;

    wifi_scan_config_t cfg = {
        .show_hidden = false,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time.active.min = 120,
        .scan_time.active.max = 320,
    };

    esp_err_t err = esp_wifi_scan_start(&cfg, true);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "escaneo falló: %s", esp_err_to_name(err));
        return 0;
    }

    uint16_t encontradas = 0;
    if (esp_wifi_scan_get_ap_num(&encontradas) != ESP_OK) return 0;
    if (encontradas > maximo) encontradas = maximo;

    if (esp_wifi_scan_get_ap_records(&encontradas, lista) != ESP_OK) return 0;
    ESP_LOGI(TAG, "escaneo: %u redes", encontradas);
    return encontradas;
}
