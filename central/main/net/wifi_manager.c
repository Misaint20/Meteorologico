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

/* 1+2+4+8+16 s: unos 31 s de reintentos y la red se da por perdida. */
#define MAX_INTENTOS 5

static EventGroupHandle_t s_eventos = NULL;
static TimerHandle_t s_timer_reintento = NULL;
static esp_netif_t *s_netif_ap = NULL;
static volatile int s_reintentos = 0;
static volatile bool s_conectado = false;
static bool s_iniciado = false;
static bool s_sta_configurada = false;

static void copiar_ip(const char *ifkey, char *destino, size_t largo) {
    destino[0] = '\0';
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey(ifkey);
    if (!netif) return;

    esp_netif_ip_info_t info;
    if (esp_netif_get_ip_info(netif, &info) != ESP_OK || info.ip.addr == 0) return;
    esp_ip4addr_ntoa(&info.ip, destino, (int)largo);
}

/* Cada esp_wifi_connect() deja el AP sin responder mientras escanea. */
static bool puede_conectar(void) {
    return s_sta_configurada && s_reintentos < MAX_INTENTOS;
}

/* Con el AP encendido se usa AP+STA porque el escaneo del panel necesita STA. */
static wifi_mode_t modo_para(bool ap_activo) {
    if (ap_activo || !s_sta_configurada) return WIFI_MODE_APSTA;
    return WIFI_MODE_STA;
}

static void programar_reintento(void) {
    if (!s_sta_configurada) return;

    if (!puede_conectar()) {
        ESP_LOGW(TAG, "red \"%s\" sin respuesta; dejo de reintentar (guarda otra red en el panel)",
                 cfg_wifi_ssid());
        return;
    }

    int intento = ++s_reintentos;
    uint32_t espera_ms = 1000u << (intento - 1);
    ESP_LOGW(TAG, "reintento %d/%d en %ums", intento, MAX_INTENTOS, espera_ms);
    if (s_timer_reintento) xTimerStart(s_timer_reintento, 0);
}

static void al_expirar_reintento(TimerHandle_t timer) {
    (void)timer;
    /* El temporizador solo se arma cuando queda presupuesto. */
    if (s_sta_configurada) esp_wifi_connect();
}

static void manejador_eventos(void *arg, esp_event_base_t base, int32_t id, void *datos) {
    (void)arg;

    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (puede_conectar()) esp_wifi_connect();
        return;
    }

    if (base == WIFI_EVENT && id == WIFI_EVENT_AP_START) {
        char ip[16] = {0};
        copiar_ip("WIFI_AP_DEF", ip, sizeof(ip));
        ESP_LOGI(TAG, "punto de acceso \"%s\" disponible en http://%s/",
                 cfg_ap_ssid(), ip[0] ? ip : "192.168.4.1");
        return;
    }

    if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STACONNECTED) {
        ESP_LOGI(TAG, "cliente conectado al punto de acceso");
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
        if (s_timer_reintento) xTimerStop(s_timer_reintento, 0);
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

    s_sta_configurada = cfg_wifi_configurada();
    if (!s_sta_configurada) {
        ESP_LOGW(TAG, "sin red guardada; el panel queda en el AP \"%s\" (http://192.168.4.1/)",
                 cfg_ap_ssid());
    }

    wifi_config_t ap;
    configurar_ap(&ap);

    wifi_mode_t modo = modo_para(cfg_ap_activo());
    ESP_ERROR_CHECK(esp_wifi_set_mode(modo));

    if (s_sta_configurada) aplicar_configuracion_sta();

    if (modo != WIFI_MODE_STA) {
        esp_err_t err_ap = esp_wifi_set_config(WIFI_IF_AP, &ap);
        if (err_ap != ESP_OK) ESP_LOGE(TAG, "esp_wifi_set_config(AP): %s", esp_err_to_name(err_ap));
    }

    ESP_ERROR_CHECK(esp_wifi_start());

    s_iniciado = true;
    if (s_sta_configurada) ESP_LOGI(TAG, "conectando a \"%s\"", cfg_wifi_ssid());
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
    copiar_ip("WIFI_STA_DEF", destino, largo);
}

void wifi_ap_ip(char *destino, size_t largo) {
    copiar_ip("WIFI_AP_DEF", destino, largo);
}

esp_err_t wifi_aplicar_ap(bool activo) {
    if (!s_iniciado) return ESP_ERR_INVALID_STATE;

    wifi_config_t ap;
    configurar_ap(&ap);

    wifi_mode_t modo = modo_para(activo);
    esp_err_t err = esp_wifi_set_mode(modo);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_mode: %s", esp_err_to_name(err));
        return err;
    }

    if (modo != WIFI_MODE_STA) {
        err = esp_wifi_set_config(WIFI_IF_AP, &ap);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "esp_wifi_set_config(AP): %s", esp_err_to_name(err));
            return err;
        }
    }

    if (!s_conectado && puede_conectar()) esp_wifi_connect();
    ESP_LOGI(TAG, "punto de acceso %s", modo != WIFI_MODE_STA ? "activado" : "desactivado");
    return ESP_OK;
}

esp_err_t wifi_reconectar(void) {
    if (!s_iniciado) return ESP_ERR_INVALID_STATE;

    /* Guardar una red vuelve a habilitar los intentos de conexión. */
    s_reintentos = 0;
    s_sta_configurada = cfg_wifi_configurada();
    if (!s_sta_configurada) {
        ESP_LOGW(TAG, "el SSID guardado no sirve para conectar");
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = esp_wifi_set_mode(modo_para(cfg_ap_activo()));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_mode: %s", esp_err_to_name(err));
        return err;
    }

    esp_wifi_disconnect();
    aplicar_configuracion_sta();

    err = esp_wifi_connect();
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
