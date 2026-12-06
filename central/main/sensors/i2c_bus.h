#pragma once

#include <stddef.h>
#include "esp_err.h"

#define I2C_BUS_SCL_GPIO 22
#define I2C_BUS_SDA_GPIO 21
#define I2C_BUS_PORT I2C_NUM_0
#define I2C_BUS_FREQ_HZ 100000

esp_err_t i2c_bus_init(void);

/* Escritura de n bytes a un registro/byte de comando. */
esp_err_t i2c_bus_escribir(uint8_t direccion, const uint8_t *datos, size_t largo);

/* Escritura del comando y lectura posterior en una sola transacción repetida. */
esp_err_t i2c_bus_leer(uint8_t direccion, uint8_t comando, uint8_t *buffer, size_t largo);

/* Lectura directa sin comando previo (sensores con puntero interno). */
esp_err_t i2c_bus_leer_directo(uint8_t direccion, uint8_t *buffer, size_t largo);

bool i2c_bus_detectar(uint8_t direccion);
