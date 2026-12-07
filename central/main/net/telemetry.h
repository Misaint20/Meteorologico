#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
#include "weather_types.h"

esp_err_t telemetria_init(void);

/* false mientras el endpoint siga siendo la URL de ejemplo de Kconfig. */
bool telemetria_configurada(void);

/* JSON que comparten el POST y el panel; negativo si no cabe. */
int telemetria_serializar(const lectura_clima_t *lectura, char *destino, size_t largo);

/* Envía la lectura como JSON al endpoint configurado. Reintenta una vez. */
esp_err_t telemetria_enviar(const lectura_clima_t *lectura);
