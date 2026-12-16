idf_component_register(
    SRCS "cleanwave_sensors.c"
    INCLUDE_DIRS "include"
    REQUIRES
        esp_adc
        driver
        esp_common
        log
        ds18b20
        onewire_bus
)