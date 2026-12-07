#include "bh1750.h"

#include <math.h>
#include <stdbool.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2c_bus.h"

static const char *TAG = "bh1750";

#define OPC_CONTINUO_ALTA_RES 0x10

static bool s_ya_aviso = false;

esp_err_t bh1750_init(void) {
    uint8_t opc = OPC_CONTINUO_ALTA_RES;
    esp_err_t err = i2c_bus_escribir(BH1750_DIRECCION, &opc, 1);
    if (err != ESP_OK) {
        if (!s_ya_aviso) ESP_LOGE(TAG, "sin respuesta en 0x%02X: %s", BH1750_DIRECCION, esp_err_to_name(err));
        s_ya_aviso = true;
        return err;
    }
    vTaskDelay(pdMS_TO_TICKS(180)); /* primera integración de 120 ms */
    s_ya_aviso = false;
    ESP_LOGI(TAG, "listo en modo continuo 1 lx");
    return ESP_OK;
}

float bh1750_leer_lux(void) {
    uint8_t d[2];
    if (i2c_bus_leer_directo(BH1750_DIRECCION, d, sizeof(d)) != ESP_OK) return NAN;
    uint16_t nivel = (uint16_t)((d[0] << 8) | d[1]);
    return (float)nivel / 1.2f;
}
