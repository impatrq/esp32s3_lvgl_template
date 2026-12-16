
#ifndef __LVGL_UI_H__
#define __LVGL_UI_H__

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* Lecturas electricas originales */
    int ph_raw;
    int ph_mv;

    int tds_raw;
    int tds_mv;

    int turbidity_raw;
    int turbidity_mv;

    /* Mediciones convertidas y calibradas */
    float ph_value;
    bool ph_valid;

    float tds_mg_l;
    bool tds_valid;

    float turbidity_ntu;
    bool turbidity_valid;

    /* Temperatura */
    float temperature_c;
    bool temperature_valid;

} ui_sensor_data_t;

void lvgl_ui_start(void);

void lvgl_ui_update_sensor_data(const ui_sensor_data_t *data);

#ifdef __cplusplus
}
#endif

#endif
