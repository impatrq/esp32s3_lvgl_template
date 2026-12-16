
#include "esp_lvgl_port.h"

#include "bsp_i2c.h"
#include "bsp_display.h"
#include "bsp_touch.h"
#include "bsp_lvgl.h"

#include "lvgl_ui.h"
#include "cleanwave_sensors.h"

#include "esp_log.h"
#include "esp_err.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "CLEANWAVE_MAIN";


/* Valores de pH para la demostracion */
static const float PH_SIMULADO[] = {
    7.0f,
    7.5f,
    6.7f
};


/* Tarea de lectura de los sensores */
static void sensors_task(void *pvParameters)
{
    (void)pvParameters;

    cleanwave_sensor_data_t measurements = {0};

    int ph_index = 0;
    int ph_hold = 0;

    while (1) {

        esp_err_t err = cleanwave_sensors_read(&measurements);

        if (err == ESP_OK) {

            float ph_value = PH_SIMULADO[ph_index];

            ESP_LOGI(
                TAG,
                "pH SIMULADO: %.1f",
                (double)ph_value
            );

            ESP_LOGI(
                TAG,
                "TDS REAL: RAW=%d | %d mV",
                measurements.tds_raw,
                measurements.tds_mv
            );

            ESP_LOGI(
                TAG,
                "TURBIDEZ SIMULADA: 1.0 NTU"
            );

            if (measurements.temperature_valid) {
                ESP_LOGI(
                    TAG,
                    "TEMPERATURA REAL: %.2f C",
                    (double)measurements.temperature_c
                );
            } else {
                ESP_LOGW(TAG, "Temperatura no disponible");
            }


            /* Preparar los datos para la interfaz */
            ui_sensor_data_t ui_data = {

                /* pH: simulacion */
                .ph_raw = measurements.ph_raw,
                .ph_mv = measurements.ph_mv,
                .ph_value = ph_value,
                .ph_valid = true,

                /* TDS: lectura real RAW */
                .tds_raw = measurements.tds_raw,
                .tds_mv = measurements.tds_mv,
                .tds_mg_l = 0.0f,
                .tds_valid = false,

                /* Turbidez: simulacion de agua clara */
                .turbidity_raw = measurements.turbidity_raw,
                .turbidity_mv = measurements.turbidity_mv,
                .turbidity_ntu = 1.0f,
                .turbidity_valid = true,

                /* Temperatura: sensor real */
                .temperature_c = measurements.temperature_c,
                .temperature_valid = measurements.temperature_valid
            };

            lvgl_ui_update_sensor_data(&ui_data);


            /* Mantener cada valor de pH durante 3 lecturas.
               La tarea lee cada 2 segundos. */

            ph_hold++;

            if (ph_hold >= 3) {
                ph_hold = 0;
                ph_index = (ph_index + 1) % 3;
            }

        } else {
            ESP_LOGE(
                TAG,
                "Error leyendo sensores: %s",
                esp_err_to_name(err)
            );
        }

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}


/* Inicio de CLEAN WAVE */
void app_main(void)
{
    ESP_LOGI(TAG, "Iniciando CLEAN WAVE");

    i2c_master_bus_handle_t i2c_bus = bsp_i2c_init();

    bsp_display_init();
    bsp_touch_init(i2c_bus);

    ESP_ERROR_CHECK(bsp_lvgl_init());

    bsp_display_brightness_init();
    bsp_display_set_brightness(100);

    if (lvgl_port_lock(0)) {
        lvgl_ui_start();
        lvgl_port_unlock();
    }

    ESP_LOGI(TAG, "Inicializando sensores...");

    esp_err_t sensor_err = cleanwave_sensors_init();

    if (sensor_err == ESP_OK) {

        ESP_LOGI(TAG, "Sensores inicializados");

        BaseType_t result = xTaskCreate(
            sensors_task,
            "sensors_task",
            4096,
            NULL,
            5,
            NULL
        );

        if (result != pdPASS) {
            ESP_LOGE(TAG, "No se pudo crear la tarea");
        }

    } else {
        ESP_LOGE(
            TAG,
            "Error inicializando sensores: %s",
            esp_err_to_name(sensor_err)
        );
    }
}
