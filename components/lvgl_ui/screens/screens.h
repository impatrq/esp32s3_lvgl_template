#ifndef __SCREENS_H__
#define __SCREENS_H__

#include "lvgl.h"

#define SCREEN_REGISTER(name, scr, fn_name) \
    { name, &scr, scr_##fn_name##_prepare, \
      scr_##fn_name##_init, scr_##fn_name##_uninit, \
      scr_##fn_name##_step }

/**
 * CLEAN WAVE screens
 */
typedef enum {
    SCREEN_MAIN = 0,   // Portada CLEAN WAVE
    SCREEN_PH,         // Medicion de pH
    SCREEN_TEMP,       // Temperatura
    SCREEN_TURB,       // Turbidez
    SCREEN_TDS,        // Solidos disueltos
    SCREEN_MAX
} ui_screens_t;

/**
 * Screen descriptor
 */
typedef struct {
    const char *name;
    lv_obj_t **screen_obj;
    void (*prepare)(void);
    void (*init)(void);
    void (*uninit)(void);
    void (*step)(void);
} screen_config_t;

void ui_screens_prepare(void);
void ui_screens_step(void);

ui_screens_t ui_screens_get_current(void);

void ui_screens_navigate(ui_screens_t screen);

void ui_screens_on_activity(void);

#endif