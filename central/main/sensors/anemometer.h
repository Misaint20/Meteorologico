#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define ANEMOMETRO_GPIO 25

esp_err_t anemometro_init(void);

/* Devuelve los pulsos acumulados y reinicia el contador de forma atómica. */
uint32_t anemometro_pulsos_y_reiniciar(void);

/* false hasta el primer pulso desde el arranque. */
bool anemometro_confirmado(void);
