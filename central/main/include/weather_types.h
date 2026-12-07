#pragma once

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

/* Máscara de sensores que respondieron en el último muestreo. */
typedef enum {
    SENSOR_BMP280 = 1u << 0,
    SENSOR_DHT11 = 1u << 1,
    SENSOR_BH1750 = 1u << 2,
    SENSOR_SUELO = 1u << 3,
    SENSOR_ANEMOMETRO = 1u << 4,
} sensor_bit_t;

typedef struct {
    float temperatura_c;
    float presion_hpa;
    float humedad_pct;
    float lux;
    float radiacion_wm2;
    float suelo_pct;
    float viento_ms;
    float viento_kmh;
    float racha_kmh;
    uint32_t secuencia;
    uint32_t sensores_ok;
    int64_t uptime_s;
} lectura_clima_t;

/* En NAN, no en 0: un cero se publicaría como medida real y el servidor lo rechaza. */
static inline lectura_clima_t lectura_vacia(void) {
    return (lectura_clima_t){
        .temperatura_c = NAN,
        .presion_hpa = NAN,
        .humedad_pct = NAN,
        .lux = NAN,
        .radiacion_wm2 = NAN,
        .suelo_pct = NAN,
        .viento_ms = NAN,
        .viento_kmh = NAN,
        .racha_kmh = NAN,
    };
}

#define LECTURA_VACIA() lectura_vacia()

static inline void lectura_marcar(lectura_clima_t *l, sensor_bit_t bit) {
    l->sensores_ok |= (uint32_t)bit;
}

static inline bool lectura_tiene(const lectura_clima_t *l, sensor_bit_t bit) {
    return (l->sensores_ok & (uint32_t)bit) != 0;
}
