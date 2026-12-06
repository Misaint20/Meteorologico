#pragma once

#include <math.h>
#include "esp_err.h"

esp_err_t suelo_init(void);

/* Devuelve NAN si la lectura ADC falla. */
float suelo_leer_pct(void);
