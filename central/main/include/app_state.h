#pragma once

#include "weather_types.h"

/* Estado compartido entre la tarea de muestreo y los consumidores (HTTP/telemetría). */
void app_state_guardar(const lectura_clima_t *lectura);

void app_state_copiar(lectura_clima_t *destino);
