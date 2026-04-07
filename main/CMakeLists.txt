idf_component_register(
    SRCS "esp32_gatt_debug.c"
    INCLUDE_DIRS "."
    REQUIRES bt nvs_flash
)
