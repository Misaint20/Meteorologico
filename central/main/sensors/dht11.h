#pragma once

#include "esp_err.h"
#include "sdkconfig.h"

/* Pin configurable desde menuconfig; por defecto GPIO 4 (D4). */
#define DHT11_GPIO CONFIG_ESTACION_DHT_GPIO

esp_err_t dht11_init(void);

/* Bloquea ~20 ms durante la señal de arranque; no llamar desde ISR. */
esp_err_t dht11_leer(float *humedad_pct, float *temperatura_c);
