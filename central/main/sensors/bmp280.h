#pragma once

#include <stdint.h>
#include "esp_err.h"

#define BMP280_DIRECCION 0x76

esp_err_t bmp280_init(void);

/* Ambas lecturas usan el t_fine de la misma muestra; llamar juntas. */
esp_err_t bmp280_leer(float *temperatura_c, float *presion_hpa);
