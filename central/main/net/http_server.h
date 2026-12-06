#pragma once

#include "esp_err.h"

/* Panel de administración + API de lectura sobre la red del ESP32. */
esp_err_t http_server_iniciar(void);
