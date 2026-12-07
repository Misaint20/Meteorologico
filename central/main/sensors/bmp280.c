#include "bmp280.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"

static const char *TAG = "bmp280";

#define REG_ID 0xD0
#define REG_CALIB 0x88
#define REG_CONFIG 0xF5
#define REG_CTRL_MEAS 0xF4
#define REG_DATOS 0xF7

typedef struct {
    uint16_t t1;
    int16_t t2;
    int16_t t3;
    uint16_t p1;
    int16_t p2;
    int16_t p3;
    int16_t p4;
    int16_t p5;
    int16_t p6;
    int16_t p7;
    int16_t p8;
    int16_t p9;
} calibracion_t;

static calibracion_t s_cal;
static bool s_listo = false;
static bool s_ya_aviso = false;

static esp_err_t leer_calibracion(void) {
    uint8_t d[24];
    esp_err_t err = i2c_bus_leer(BMP280_DIRECCION, REG_CALIB, d, sizeof(d));
    if (err != ESP_OK) return err;

    s_cal.t1 = (uint16_t)(d[0] | (d[1] << 8));
    s_cal.t2 = (int16_t)(d[2] | (d[3] << 8));
    s_cal.t3 = (int16_t)(d[4] | (d[5] << 8));
    s_cal.p1 = (uint16_t)(d[6] | (d[7] << 8));
    s_cal.p2 = (int16_t)(d[8] | (d[9] << 8));
    s_cal.p3 = (int16_t)(d[10] | (d[11] << 8));
    s_cal.p4 = (int16_t)(d[12] | (d[13] << 8));
    s_cal.p5 = (int16_t)(d[14] | (d[15] << 8));
    s_cal.p6 = (int16_t)(d[16] | (d[17] << 8));
    s_cal.p7 = (int16_t)(d[18] | (d[19] << 8));
    s_cal.p8 = (int16_t)(d[20] | (d[21] << 8));
    s_cal.p9 = (int16_t)(d[22] | (d[23] << 8));

    return (s_cal.t1 == 0 || s_cal.p1 == 0) ? ESP_ERR_INVALID_RESPONSE : ESP_OK;
}

esp_err_t bmp280_init(void) {
    uint8_t id = 0;
    esp_err_t err = i2c_bus_leer(BMP280_DIRECCION, REG_ID, &id, 1);
    if (err != ESP_OK) {
        if (!s_ya_aviso) ESP_LOGE(TAG, "sin respuesta en 0x%02X: %s", BMP280_DIRECCION, esp_err_to_name(err));
        s_ya_aviso = true;
        return err;
    }
    if (id != 0x58 && id != 0x60) {
        if (!s_ya_aviso) ESP_LOGE(TAG, "chip id inesperado 0x%02X (se esperaba 0x58)", id);
        s_ya_aviso = true;
        return ESP_ERR_NOT_FOUND;
    }

    err = leer_calibracion();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "calibración inválida: %s", esp_err_to_name(err));
        return err;
    }

    /* standby 500 ms, filtro IIR x16 */
    uint8_t config = (0b100 << 5) | (0b100 << 2);
    err = i2c_bus_escribir(BMP280_DIRECCION, (uint8_t[]){REG_CONFIG, config}, 2);
    if (err != ESP_OK) return err;

    /* modo normal, presión x16, temperatura x2 */
    uint8_t ctrl = (0b010 << 5) | (0b101 << 2) | 0b11;
    err = i2c_bus_escribir(BMP280_DIRECCION, (uint8_t[]){REG_CTRL_MEAS, ctrl}, 2);
    if (err != ESP_OK) return err;

    vTaskDelay(pdMS_TO_TICKS(50));
    s_listo = true;
    s_ya_aviso = false;
    ESP_LOGI(TAG, "iniciado (chip 0x%02X)", id);
    return ESP_OK;
}

esp_err_t bmp280_leer(float *temperatura_c, float *presion_hpa) {
    if (!s_listo) return ESP_ERR_INVALID_STATE;

    uint8_t d[6];
    esp_err_t err = i2c_bus_leer(BMP280_DIRECCION, REG_DATOS, d, sizeof(d));
    if (err != ESP_OK) return err;

    int32_t adc_p = (int32_t)(((uint32_t)d[0] << 12) | ((uint32_t)d[1] << 4) | (d[2] >> 4));
    int32_t adc_t = (int32_t)(((uint32_t)d[3] << 12) | ((uint32_t)d[4] << 4) | (d[5] >> 4));
    if (adc_p == 0x80000 || adc_t == 0x80000) return ESP_ERR_INVALID_RESPONSE;

    double var1 = ((double)adc_t / 16384.0 - (double)s_cal.t1 / 1024.0) * (double)s_cal.t2;
    double var2 = ((double)adc_t / 131072.0 - (double)s_cal.t1 / 8192.0);
    var2 = var2 * var2 * (double)s_cal.t3;
    double t_fine = var1 + var2;

    *temperatura_c = (float)(t_fine / 5120.0);

    int64_t p_var1 = (int64_t)t_fine - 128000;
    int64_t p_var2 = p_var1 * p_var1 * (int64_t)s_cal.p6;
    p_var2 += (p_var1 * (int64_t)s_cal.p5) << 17;
    p_var2 += (int64_t)s_cal.p4 << 35;
    p_var1 = ((p_var1 * p_var1 * (int64_t)s_cal.p3) >> 8) + ((p_var1 * (int64_t)s_cal.p2) << 12);
    p_var1 = ((((int64_t)1 << 47) + p_var1) * (int64_t)s_cal.p1) >> 33;

    if (p_var1 == 0) return ESP_ERR_INVALID_RESPONSE;

    int64_t p = 1048576 - adc_p;
    p = (((p << 31) - p_var2) * 3125) / p_var1;
    p_var1 = ((int64_t)s_cal.p9 * (p >> 13) * (p >> 13)) >> 25;
    p_var2 = ((int64_t)s_cal.p8 * p) >> 19;
    p = ((p + p_var1 + p_var2) >> 8) + ((int64_t)s_cal.p7 << 4);

    *presion_hpa = (float)((double)p / 25600.0);
    return ESP_OK;
}
