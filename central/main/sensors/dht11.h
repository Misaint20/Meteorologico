#pragma once

#include "esp_err.h"

#define DHT11_GPIO 4

esp_err_t dht11_init(void);

/* Bloquea ~20 ms durante la señal de arranque; no llamar desde ISR. */
esp_err_t dht11_leer(float *humedad_pct, float *temperatura_c);
