#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

/* Ajustes persistidos en NVS; los valores de fábrica salen de Kconfig. */
esp_err_t cfg_init(void);

const char *cfg_wifi_ssid(void);
const char *cfg_wifi_password(void);

bool cfg_wifi_configurada(void);

esp_err_t cfg_guardar_wifi(const char *ssid, const char *password);

/* Endpoint de telemetría (la web TanStack); editable desde el panel. */
const char *cfg_server_url(void);
esp_err_t cfg_guardar_servidor(const char *url);

bool cfg_ap_activo(void);
esp_err_t cfg_guardar_ap(bool activo);

const char *cfg_ap_ssid(void);
const char *cfg_ap_password(void);
