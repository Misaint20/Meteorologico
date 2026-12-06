#pragma once

#include "esp_err.h"

#define BH1750_DIRECCION 0x23

esp_err_t bh1750_init(void);

/* Devuelve NAN si el sensor no responde. */
float bh1750_leer_lux(void);
