#ifndef __SCREENS_UPDATE_H__
#define __SCREENS_UPDATE_H__

#include "lvgl_ui.h"

typedef enum {
    UI_UPDATE_SENSOR_DATA = 0,
    UI_UPDATE_MAX
} ui_update_cmd_t;

void ui_update_init(void);

void ui_update_cmd(ui_update_cmd_t cmd, const void *data);

void ui_update_sensor_data(const ui_sensor_data_t *data);

void ui_update_screens(void);

#endif