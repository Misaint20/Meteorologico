#include "http_server.h"

#include <stdio.h>
#include <string.h>

#include "app_state.h"
#include "dashboard.h"
#include "device_config.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "telemetry.h"
#include "wifi_manager.h"

static const char *TAG = "http";

static httpd_handle_t s_servidor = NULL;
static esp_timer_handle_t s_timer_pendiente = NULL;

static char s_ssid_pendiente[33];
static char s_pass_pendiente[65];
static bool s_hay_wifi_pendiente = false;
static bool s_ap_pendiente = false;
static bool s_hay_ap_pendiente = false;

/* Se aplican después de responder: apagar el AP corta la conexión del cliente. */
static void aplicar_pendientes(void *arg)
{
    (void)arg;

    if (s_hay_ap_pendiente)
    {
        s_hay_ap_pendiente = false;
        ESP_ERROR_CHECK_WITHOUT_ABORT(cfg_guardar_ap(s_ap_pendiente));
        wifi_aplicar_ap(s_ap_pendiente);
    }

    if (s_hay_wifi_pendiente)
    {
        s_hay_wifi_pendiente = false;
        if (cfg_guardar_wifi(s_ssid_pendiente, s_pass_pendiente) == ESP_OK)
        {
            wifi_reconectar();
        }
    }
}

static void programar_pendientes(uint32_t espera_ms)
{
    esp_timer_stop(s_timer_pendiente);
    esp_timer_start_once(s_timer_pendiente, (uint64_t)espera_ms * 1000);
}

static void cabeceras_cors(httpd_req_t *req)
{
    httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Private-Network", "true");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Headers", "content-type");
    httpd_resp_set_hdr(req, "Access-Control-Allow-Methods", "GET, POST, OPTIONS");
}

static size_t agregar_escapado(char *destino, size_t largo, size_t pos, const char *texto);

static esp_err_t responder_json(httpd_req_t *req, const char *cuerpo)
{
    cabeceras_cors(req);
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, cuerpo);
}

static esp_err_t manejar_raiz(httpd_req_t *req)
{
    cabeceras_cors(req);
    /* Evita que el móvil muestre un panel de un firmware anterior. */
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_sendstr(req, dashboard_html());
}

static esp_err_t manejar_clima(httpd_req_t *req)
{
    static char cuerpo[768];
    lectura_clima_t lectura;
    app_state_copiar(&lectura);

    if (telemetria_serializar(&lectura, cuerpo, sizeof(cuerpo)) < 0)
    {
        cabeceras_cors(req);
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "lectura no disponible");
    }
    return responder_json(req, cuerpo);
}

static esp_err_t manejar_estado(httpd_req_t *req)
{
    static char cuerpo[480];
    char ssid[33] = {0};
    char ip[16] = {0};
    char ap_ip[16] = {0};
    char ssid_json[80] = {0};
    char ap_json[80] = {0};
    char servidor_json[160] = {0};

    wifi_ssid_actual(ssid, sizeof(ssid));
    wifi_ip_actual(ip, sizeof(ip));
    wifi_ap_ip(ap_ip, sizeof(ap_ip));
    if (ap_ip[0] == '\0')
        strlcpy(ap_ip, "192.168.4.1", sizeof(ap_ip));

    /* El SSID lo elige el usuario: se escapa antes de meterlo en el JSON. */
    ssid_json[agregar_escapado(ssid_json, sizeof(ssid_json), 0, ssid)] = '\0';
    ap_json[agregar_escapado(ap_json, sizeof(ap_json), 0, cfg_ap_ssid())] = '\0';
    servidor_json[agregar_escapado(servidor_json, sizeof(servidor_json), 0, cfg_server_url())] = '\0';

    snprintf(cuerpo, sizeof(cuerpo),
             "{\"conectado\":%s,\"ssid\":\"%s\",\"ip\":\"%s\",\"rssi\":%d,"
             "\"ap_activo\":%s,\"ap_ssid\":\"%s\",\"ap_ip\":\"%s\","
             "\"servidor\":\"%s\",\"uptime\":%lld}",
             wifi_conectado() ? "true" : "false", ssid_json, ip, (int)wifi_rssi(),
             (cfg_ap_activo() || !cfg_wifi_configurada()) ? "true" : "false", ap_json, ap_ip,
             servidor_json, (long long)(esp_timer_get_time() / 1000000));

    return responder_json(req, cuerpo);
}

static size_t agregar_escapado(char *destino, size_t largo, size_t pos, const char *texto)
{
    for (const char *p = texto; *p && pos + 2 < largo; p++)
    {
        if (*p == '"' || *p == '\\')
            destino[pos++] = '\\';
        destino[pos++] = *p;
    }
    return pos;
}

static esp_err_t manejar_scan(httpd_req_t *req)
{
    static char cuerpo[1500];
    static wifi_ap_record_t redes[WIFI_MAX_REDES];

    uint16_t cantidad = wifi_escanear(redes, WIFI_MAX_REDES);

    size_t pos = 0;
    pos += snprintf(cuerpo + pos, sizeof(cuerpo) - pos, "{\"redes\":[");

    bool primero = true;
    for (uint16_t i = 0; i < cantidad && pos < sizeof(cuerpo) - 80; i++)
    {
        if (redes[i].ssid[0] == '\0')
            continue;

        if (!primero)
            cuerpo[pos++] = ',';
        primero = false;

        pos += snprintf(cuerpo + pos, sizeof(cuerpo) - pos, "{\"ssid\":\"");
        pos = agregar_escapado(cuerpo, sizeof(cuerpo), pos, (const char *)redes[i].ssid);
        pos += snprintf(cuerpo + pos, sizeof(cuerpo) - pos, "\",\"rssi\":%d,\"canal\":%d,\"segura\":%s}",
                        redes[i].rssi, redes[i].primary, redes[i].authmode != WIFI_AUTH_OPEN ? "true" : "false");
    }

    snprintf(cuerpo + pos, sizeof(cuerpo) - pos, "],\"cantidad\":%u}", cantidad);
    return responder_json(req, cuerpo);
}

static bool extraer_cadena(const char *cuerpo, const char *clave, char *destino, size_t largo)
{
    char patron[24];
    snprintf(patron, sizeof(patron), "\"%s\"", clave);

    const char *p = strstr(cuerpo, patron);
    if (!p)
        return false;

    p += strlen(patron);
    while (*p == ' ' || *p == ':' || *p == '\t')
        p++;
    if (*p != '"')
        return false;
    p++;

    size_t i = 0;
    while (*p && *p != '"' && i + 1 < largo)
    {
        if (*p == '\\' && p[1])
            p++;
        destino[i++] = *p++;
    }
    destino[i] = '\0';
    return i > 0;
}

static bool extraer_booleano(const char *cuerpo, const char *clave, bool *destino)
{
    char patron[24];
    snprintf(patron, sizeof(patron), "\"%s\"", clave);

    const char *p = strstr(cuerpo, patron);
    if (!p)
        return false;

    p += strlen(patron);
    while (*p == ' ' || *p == ':' || *p == '\t')
        p++;

    if (strncmp(p, "true", 4) == 0)
    {
        *destino = true;
        return true;
    }
    if (strncmp(p, "false", 5) == 0)
    {
        *destino = false;
        return true;
    }
    return false;
}

static esp_err_t leer_cuerpo(httpd_req_t *req, char *buffer, size_t largo)
{
    if (req->content_len == 0 || req->content_len >= largo)
        return ESP_ERR_INVALID_SIZE;

    size_t recibido = 0;
    while (recibido < req->content_len)
    {
        int leidos = httpd_req_recv(req, buffer + recibido, req->content_len - recibido);
        if (leidos <= 0)
            return ESP_FAIL;
        recibido += (size_t)leidos;
    }
    buffer[recibido] = '\0';
    return ESP_OK;
}

static esp_err_t manejar_wifi(httpd_req_t *req)
{
    cabeceras_cors(req);

    char cuerpo[320];
    if (leer_cuerpo(req, cuerpo, sizeof(cuerpo)) != ESP_OK)
    {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "cuerpo invalido");
    }

    char ssid[33] = {0};
    char password[65] = {0};

    if (!extraer_cadena(cuerpo, "ssid", ssid, sizeof(ssid)))
    {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "falta ssid");
    }
    extraer_cadena(cuerpo, "password", password, sizeof(password));

    strlcpy(s_ssid_pendiente, ssid, sizeof(s_ssid_pendiente));
    strlcpy(s_pass_pendiente, password, sizeof(s_pass_pendiente));
    s_hay_wifi_pendiente = true;
    programar_pendientes(400);

    return responder_json(req, "{\"ok\":true}");
}

static esp_err_t manejar_ap(httpd_req_t *req)
{
    cabeceras_cors(req);

    char cuerpo[128];
    if (leer_cuerpo(req, cuerpo, sizeof(cuerpo)) != ESP_OK)
    {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "cuerpo invalido");
    }

    bool activo = false;
    if (!extraer_booleano(cuerpo, "activo", &activo))
    {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "falta activo");
    }

    /* Sin red guardada, apagar el AP dejaría el equipo inalcanzable. */
    if (!activo && !cfg_wifi_configurada())
    {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "guarda antes una red Wi-Fi");
    }

    s_ap_pendiente = activo;
    s_hay_ap_pendiente = true;
    programar_pendientes(500);

    return responder_json(req, "{\"ok\":true}");
}

static esp_err_t manejar_servidor(httpd_req_t *req)
{
    cabeceras_cors(req);

    char cuerpo[192];
    if (leer_cuerpo(req, cuerpo, sizeof(cuerpo)) != ESP_OK)
    {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "cuerpo invalido");
    }

    char url[129] = {0};
    if (!extraer_cadena(cuerpo, "url", url, sizeof(url)))
    {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "falta url");
    }

    /* Solo HTTP: HTTPS necesitaría certificados y ya no cabe en la partición. */
    if (strncmp(url, "http://", 7) != 0 || strlen(url) < 12)
    {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "usa http://IP:puerto/ruta");
    }

    if (cfg_guardar_servidor(url) != ESP_OK)
    {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "no se pudo guardar");
    }

    return responder_json(req, "{\"ok\":true}");
}

static esp_err_t manejar_opciones(httpd_req_t *req)
{
    cabeceras_cors(req);
    httpd_resp_set_status(req, "204 No Content");
    return httpd_resp_send(req, NULL, 0);
}

esp_err_t http_server_iniciar(void)
{
    esp_timer_create_args_t args_timer = {
        .callback = aplicar_pendientes,
        .name = "aplicar_cfg",
    };
    ESP_ERROR_CHECK(esp_timer_create(&args_timer, &s_timer_pendiente));

    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.max_uri_handlers = 10;
    cfg.stack_size = 8192;
    cfg.lru_purge_enable = true;

    esp_err_t err = httpd_start(&s_servidor, &cfg);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "httpd_start: %s", esp_err_to_name(err));
        return err;
    }

    const httpd_uri_t rutas[] = {
        {.uri = "/", .method = HTTP_GET, .handler = manejar_raiz},
        {.uri = "/api/weather", .method = HTTP_GET, .handler = manejar_clima},
        {.uri = "/api/estado", .method = HTTP_GET, .handler = manejar_estado},
        {.uri = "/api/scan", .method = HTTP_GET, .handler = manejar_scan},
        {.uri = "/api/wifi", .method = HTTP_POST, .handler = manejar_wifi},
        {.uri = "/api/ap", .method = HTTP_POST, .handler = manejar_ap},
        {.uri = "/api/servidor", .method = HTTP_POST, .handler = manejar_servidor},
        {.uri = "/api/*", .method = HTTP_OPTIONS, .handler = manejar_opciones},
    };

    for (size_t i = 0; i < sizeof(rutas) / sizeof(rutas[0]); i++)
    {
        esp_err_t r = httpd_register_uri_handler(s_servidor, &rutas[i]);
        if (r != ESP_OK)
        {
            ESP_LOGE(TAG, "registro %s: %s", rutas[i].uri, esp_err_to_name(r));
            return r;
        }
    }

    ESP_LOGI(TAG, "panel disponible en http://192.168.4.1/ (AP \"%s\") o en http://<ip>/ de la red local",
             cfg_ap_ssid());
    return ESP_OK;
}
