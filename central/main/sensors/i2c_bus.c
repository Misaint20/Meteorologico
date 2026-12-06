#include "i2c_bus.h"

#include <string.h>

#include "driver/i2c.h"
#include "esp_log.h"

static const char *TAG = "i2c_bus";
static bool s_instalado = false;

esp_err_t i2c_bus_init(void) {
    if (s_instalado) return ESP_OK;

    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_BUS_SDA_GPIO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_io_num = I2C_BUS_SCL_GPIO,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_BUS_FREQ_HZ,
    };

    esp_err_t err = i2c_param_config(I2C_BUS_PORT, &conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2c_param_config: %s", esp_err_to_name(err));
        return err;
    }

    err = i2c_driver_install(I2C_BUS_PORT, conf.mode, 0, 0, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2c_driver_install: %s", esp_err_to_name(err));
        return err;
    }

    s_instalado = true;
    ESP_LOGI(TAG, "bus listo SDA=%d SCL=%d %d Hz", I2C_BUS_SDA_GPIO, I2C_BUS_SCL_GPIO, I2C_BUS_FREQ_HZ);
    return ESP_OK;
}

esp_err_t i2c_bus_escribir(uint8_t direccion, const uint8_t *datos, size_t largo) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (direccion << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write(cmd, (uint8_t *)datos, largo, true);
    i2c_master_stop(cmd);
    esp_err_t err = i2c_master_cmd_begin(I2C_BUS_PORT, cmd, pdMS_TO_TICKS(200));
    i2c_cmd_link_delete(cmd);
    return err;
}

esp_err_t i2c_bus_leer(uint8_t direccion, uint8_t comando, uint8_t *buffer, size_t largo) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (direccion << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, comando, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (direccion << 1) | I2C_MASTER_READ, true);
    if (largo > 1) {
        i2c_master_read(cmd, buffer, largo - 1, I2C_MASTER_ACK);
    }
    i2c_master_read_byte(cmd, buffer + largo - 1, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    esp_err_t err = i2c_master_cmd_begin(I2C_BUS_PORT, cmd, pdMS_TO_TICKS(200));
    i2c_cmd_link_delete(cmd);
    return err;
}

esp_err_t i2c_bus_leer_directo(uint8_t direccion, uint8_t *buffer, size_t largo) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (direccion << 1) | I2C_MASTER_READ, true);
    if (largo > 1) {
        i2c_master_read(cmd, buffer, largo - 1, I2C_MASTER_ACK);
    }
    i2c_master_read_byte(cmd, buffer + largo - 1, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    esp_err_t err = i2c_master_cmd_begin(I2C_BUS_PORT, cmd, pdMS_TO_TICKS(200));
    i2c_cmd_link_delete(cmd);
    return err;
}

bool i2c_bus_detectar(uint8_t direccion) {
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (direccion << 1) | I2C_MASTER_WRITE, true);
    i2c_master_stop(cmd);
    esp_err_t err = i2c_master_cmd_begin(I2C_BUS_PORT, cmd, pdMS_TO_TICKS(50));
    i2c_cmd_link_delete(cmd);
    return err == ESP_OK;
}
