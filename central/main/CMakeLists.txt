idf_component_register(
    SRCS
        "main.c"
        "sensors/i2c_bus.c"
        "sensors/bmp280.c"
        "sensors/dht11.c"
        "sensors/bh1750.c"
        "sensors/soil.c"
        "sensors/anemometer.c"
        "net/device_config.c"
        "net/wifi_manager.c"
        "net/telemetry.c"
        "net/http_server.c"
        "net/dashboard.c"
    INCLUDE_DIRS "." "include" "sensors" "net"
    REQUIRES driver esp_driver_gpio esp_adc esp_wifi esp_event esp_netif esp_http_client esp_http_server esp_timer nvs_flash
)
