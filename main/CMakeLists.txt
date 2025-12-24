idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    PRIV_REQUIRES dht flame_sensor mq135 i2c_lcd nvs_flash esp_wifi esp_event mqtt esp_http_client
)
