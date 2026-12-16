SET(SOURCES screens/ui_scrCLEAN_WAVE.c
    screens/ui_scrPh.c
    screens/ui_scrTEMP1.c
    screens/ui_scrcTURB2.c
    screens/ui_scrTDS3.c
    ui.c
    components/ui_comp_hook.c
    ui_helpers.c
    images/ui_img_logo_cleanwave_100x100_png.c)

add_library(ui ${SOURCES})
