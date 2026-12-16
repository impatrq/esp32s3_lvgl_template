#ifndef CLEANWAVE_SENSORS_H
#define CLEANWAVE_SENSORS_H

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef struct {
    int ph_raw;
    int tds_raw;
    int turbidity_raw;

    int ph_mv;
    int tds_mv;
    int turbidity_mv;

    float temperature_c;
    bool temperature_valid;

} cleanwave_sensor_data_t;

esp_err_t cleanwave_sensors_init(void);

esp_err_t cleanwave_sensors_read(
    cleanwave_sensor_data_t *data
);

#endif