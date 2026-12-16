idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES
        nvs_flash
        esp_bsp
        lvgl_ui
        espressif__esp_lvgl_port
        cleanwave_sensors
)