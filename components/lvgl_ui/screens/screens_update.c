
#include "screens_update.h"
#include "lvgl.h"
#include "ui.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#include "esp_log.h"
#include "esp_err.h"

#define UPDATE_QUEUE_DEPTH 5

#define PH_MAX 140
#define TDS_RAW_MAX 4095
#define TURB_MAX 30
#define TEMP_MAX 500

#define TEMP_MARKER_START_X 24
#define TEMP_MARKER_TRAVEL 170

static const char *TAG = "screens_update";

typedef struct {
    ui_update_cmd_t cmd;
    ui_sensor_data_t sensor_data;
} ui_cmd_msg_t;

static QueueHandle_t s_queue = NULL;


/* Limita valores a un rango */
static float limit_value(float value, float min, float max)
{
    if (value < min) return min;
    if (value > max) return max;
    return value;
}


/* pH: valor simulado entre 0 y 14 */
static void update_ph(const ui_sensor_data_t *data)
{
    if (!data->ph_valid ||
        data->ph_value < 0 ||
        data->ph_value > 14) {
        return;
    }

    int value = (int)(data->ph_value * 10.0f + 0.5f);

    if (ui_ArcPh != NULL) {
        lv_arc_set_range(ui_ArcPh, 0, PH_MAX);
        lv_arc_set_value(ui_ArcPh, value);
    }

    if (ui_Ph_pct != NULL) {
        lv_label_set_text_fmt(
            ui_Ph_pct,
            "%d.%d pH",
            value / 10,
            value % 10
        );
    }

    if (ui_Ph_estado != NULL) {
        lv_label_set_text(ui_Ph_estado, "SIMULADO");
    }
}


/* TDS: lectura RAW REAL del ADC */
static void update_tds(const ui_sensor_data_t *data)
{
    int raw = data->tds_raw;

    if (raw < 0) raw = 0;
    if (raw > TDS_RAW_MAX) raw = TDS_RAW_MAX;

    if (ui_ArcTDS3 != NULL) {
        lv_arc_set_range(ui_ArcTDS3, 0, TDS_RAW_MAX);
        lv_arc_set_value(ui_ArcTDS3, raw);
    }

    if (ui_TDS_pct3 != NULL) {
        lv_label_set_text_fmt(
            ui_TDS_pct3,
            "RAW: %d",
            raw
        );
    }

    if (ui_TDS_estado3 != NULL) {
        lv_label_set_text(
            ui_TDS_estado3,
            raw > 0 ? "Senal real sin calibrar" : "Sin senal"
        );
    }

    if (ui_TDS_rango3 != NULL) {
        lv_label_set_text(
            ui_TDS_rango3,
            "Escala ADC: 0-4095"
        );
    }
}


/* Turbidez: valor simulado de 1.0 NTU */
static void update_turbidity(const ui_sensor_data_t *data)
{
    if (!data->turbidity_valid ||
        data->turbidity_ntu < 0 ||
        data->turbidity_ntu > 3.0f) {
        return;
    }

    int value = (int)(data->turbidity_ntu * 10.0f + 0.5f);

    if (ui_ArcPh2 != NULL) {
        lv_arc_set_range(ui_ArcPh2, 0, TURB_MAX);
        lv_arc_set_value(ui_ArcPh2, value);
    }

    if (ui_TURB_pct2 != NULL) {
        lv_label_set_text_fmt(
            ui_TURB_pct2,
            "%d.%d NTU",
            value / 10,
            value % 10
        );
    }

    if (ui_TURB_estado2 != NULL) {
        lv_label_set_text(
            ui_TURB_estado2,
            "SIMULADO: agua clara"
        );
    }

    if (ui_TURB_rango2 != NULL) {
        lv_label_set_text(
            ui_TURB_rango2,
            "Maximo: 3 NTU"
        );
    }
}


/* Temperatura: lectura REAL del DS18B20 */
static void update_temperature(const ui_sensor_data_t *data)
{
    if (!data->temperature_valid) {
        return;
    }

    float value = limit_value(
        data->temperature_c,
        0,
        50
    );

    int tenths = (int)(value * 10.0f + 0.5f);

    if (ui_BarTEMP != NULL) {
        lv_bar_set_range(ui_BarTEMP, 0, TEMP_MAX);
        lv_bar_set_value(
            ui_BarTEMP,
            tenths,
            LV_ANIM_OFF
        );
    }

    if (ui_FANELLO_TEMP != NULL) {
        int marker_x = TEMP_MARKER_START_X +
            (int)(value * TEMP_MARKER_TRAVEL / 50.0f + 0.5f);

        lv_obj_set_x(ui_FANELLO_TEMP, marker_x);
    }

    if (ui_TEMP_pct1 != NULL) {
        lv_label_set_text_fmt(
            ui_TEMP_pct1,
            "%d.%d C",
            tenths / 10,
            tenths % 10
        );
    }

    if (ui_TEMP_estado1 != NULL) {
        lv_label_set_text(
            ui_TEMP_estado1,
            "Lectura correcta"
        );
    }
}


/* Procesar las cuatro mediciones */
static void handle_sensor_data(const ui_sensor_data_t *data)
{
    if (data == NULL) return;

    update_ph(data);
    update_tds(data);
    update_turbidity(data);
    update_temperature(data);
}


/* Inicializar cola */
void ui_update_init(void)
{
    s_queue = xQueueCreate(
        UPDATE_QUEUE_DEPTH,
        sizeof(ui_cmd_msg_t)
    );

    ESP_ERROR_CHECK(s_queue ? ESP_OK : ESP_FAIL);
}


/* Copiar los datos recibidos */
void ui_update_cmd(ui_update_cmd_t cmd, const void *data)
{
    if (s_queue == NULL || data == NULL) return;
    if (cmd != UI_UPDATE_SENSOR_DATA) return;

    ui_cmd_msg_t msg = {
        .cmd = cmd,
        .sensor_data = *(const ui_sensor_data_t *)data
    };

    if (xQueueSend(s_queue, &msg, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Cola llena: lectura descartada");
    }
}


void ui_update_sensor_data(const ui_sensor_data_t *data)
{
    ui_update_cmd(UI_UPDATE_SENSOR_DATA, data);
}


/* Ejecutar dentro del ciclo LVGL */
void ui_update_screens(void)
{
    if (s_queue == NULL) return;

    ui_cmd_msg_t msg;

    while (xQueueReceive(s_queue, &msg, 0) == pdTRUE) {
        if (msg.cmd == UI_UPDATE_SENSOR_DATA) {
            handle_sensor_data(&msg.sensor_data);
        }
    }
}
