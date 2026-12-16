
#include "cleanwave_sensors.h"

#include "esp_log.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"

#include "onewire_bus.h"
#include "onewire_bus_impl_rmt.h"
#include "onewire_device.h"
#include "ds18b20.h"

/* ==========================================
   CONFIGURACION GENERAL
   ========================================== */

static const char *TAG = "CLEANWAVE_SENSORS";

#define ADC_SAMPLES 16
#define ADC_ATTEN   ADC_ATTEN_DB_12

/* Sensores analogicos ESP32-S3 */

#define PH_ADC_CHANNEL   ADC_CHANNEL_1  // GPIO 2
#define TDS_ADC_CHANNEL  ADC_CHANNEL_3  // GPIO 4
#define TURB_ADC_CHANNEL ADC_CHANNEL_5  // GPIO 6

/* Sensor de temperatura DS18B20 */

#define DS18B20_GPIO 7  // GPIO provisional

/* ==========================================
   VARIABLES GLOBALES
   ========================================== */

/* ADC */

static adc_oneshot_unit_handle_t s_adc1_handle = NULL;
static adc_cali_handle_t s_adc_cali_handle = NULL;

static bool s_adc_initialized = false;

/* OneWire / DS18B20 */

static onewire_bus_handle_t s_onewire_bus = NULL;
static ds18b20_device_handle_t s_ds18b20_handle = NULL;


/* ==========================================
   CONFIGURAR CANALES ADC
   ========================================== */

static esp_err_t configure_channel(adc_channel_t channel)
{
    adc_oneshot_chan_cfg_t config = {
        .atten = ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT
    };

    return adc_oneshot_config_channel(
        s_adc1_handle,
        channel,
        &config
    );
}


/* ==========================================
   INICIALIZAR SENSOR DS18B20
   ========================================== */

static esp_err_t init_ds18b20(void)
{
    /* Configuracion del bus OneWire */

    onewire_bus_config_t bus_config = {
        .bus_gpio_num = DS18B20_GPIO,
        .flags = {
            .en_pull_up = false
        }
    };

    /* Configuracion del controlador RMT */

    onewire_bus_rmt_config_t rmt_config = {
        .max_rx_bytes = 10
    };

    esp_err_t err = onewire_new_bus_rmt(
        &bus_config,
        &rmt_config,
        &s_onewire_bus
    );

    if (err != ESP_OK) {
        ESP_LOGE(TAG,
                 "Error inicializando OneWire: %s",
                 esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG,
             "Bus OneWire inicializado en GPIO %d",
             DS18B20_GPIO);

    /* Buscar dispositivos conectados */

    onewire_device_iter_handle_t iter = NULL;

    err = onewire_new_device_iter(
        s_onewire_bus,
        &iter
    );

    if (err != ESP_OK) {
        return err;
    }

    onewire_device_t device;

    bool sensor_found = false;
    esp_err_t search_result = ESP_OK;

    while ((search_result = onewire_device_iter_get_next(
                iter,
                &device)) == ESP_OK) {

        ds18b20_config_t ds_config = {};

        ds18b20_device_handle_t candidate = NULL;

        err = ds18b20_new_device_from_enumeration(
            &device,
            &ds_config,
            &candidate
        );

        if (err == ESP_OK) {

            s_ds18b20_handle = candidate;
            sensor_found = true;

            ESP_LOGI(TAG,
                     "Sensor DS18B20 detectado correctamente");

            break;
        }

        if (err != ESP_ERR_NOT_SUPPORTED) {
            search_result = err;
            break;
        }
    }

    esp_err_t delete_err = onewire_del_device_iter(iter);

    if (delete_err != ESP_OK) {
        ESP_LOGW(TAG,
                 "No se pudo liberar el iterador OneWire: %s",
                 esp_err_to_name(delete_err));
    }

    if (sensor_found) {
        return ESP_OK;
    }

    if (search_result == ESP_ERR_NOT_FOUND) {

        ESP_LOGW(TAG,
                 "No se encontro DS18B20. "
                 "Se continuara sin temperatura.");

        return ESP_ERR_NOT_FOUND;
    }

    return search_result;
}


/* ==========================================
   INICIALIZAR TODOS LOS SENSORES
   ========================================== */

esp_err_t cleanwave_sensors_init(void)
{
    if (s_adc_initialized) {
        return ESP_OK;
    }

    ESP_LOGI(TAG, "Inicializando sensores analogicos...");

    /* Configurar ADC1 */

    adc_oneshot_unit_init_cfg_t adc_config = {
        .unit_id = ADC_UNIT_1,
        .ulp_mode = ADC_ULP_MODE_DISABLE
    };

    esp_err_t err = adc_oneshot_new_unit(
        &adc_config,
        &s_adc1_handle
    );

    if (err != ESP_OK) {
        ESP_LOGE(TAG,
                 "Error inicializando ADC1: %s",
                 esp_err_to_name(err));
        return err;
    }

    /* Configurar canales */

    err = configure_channel(PH_ADC_CHANNEL);
    if (err != ESP_OK) return err;

    err = configure_channel(TDS_ADC_CHANNEL);
    if (err != ESP_OK) return err;

    err = configure_channel(TURB_ADC_CHANNEL);
    if (err != ESP_OK) return err;

    /* Calibracion ADC */

    adc_cali_curve_fitting_config_t cali_config = {
        .unit_id = ADC_UNIT_1,
        .atten = ADC_ATTEN,
        .bitwidth = ADC_BITWIDTH_DEFAULT
    };

    err = adc_cali_create_scheme_curve_fitting(
        &cali_config,
        &s_adc_cali_handle
    );

    if (err == ESP_ERR_NOT_SUPPORTED) {

        ESP_LOGW(TAG,
                 "Calibracion ADC no disponible. "
                 "Se utilizaran valores RAW.");

        s_adc_cali_handle = NULL;
    }
    else if (err != ESP_OK) {

        ESP_LOGE(TAG,
                 "Error creando calibracion ADC: %s",
                 esp_err_to_name(err));

        return err;
    }

    s_adc_initialized = true;

    ESP_LOGI(TAG,
             "Sensores analogicos inicializados correctamente");

    /* Inicializar DS18B20 */

    err = init_ds18b20();

    if (err == ESP_OK) {

        ESP_LOGI(TAG,
                 "Los cuatro sensores estan inicializados");

    }
    else if (err == ESP_ERR_NOT_FOUND) {

        ESP_LOGW(TAG,
                 "DS18B20 no detectado. "
                 "Los sensores analogicos siguen disponibles.");

    }
    else {

        ESP_LOGW(TAG,
                 "No se pudo inicializar DS18B20: %s. "
                 "Se continuara con los sensores analogicos.",
                 esp_err_to_name(err));
    }

    return ESP_OK;
}


/* ==========================================
   LEER Y PROMEDIAR CANAL ADC
   ========================================== */

static esp_err_t read_adc_average(
    adc_channel_t channel,
    int *raw_out,
    int *mv_out
)
{
    if (raw_out == NULL || mv_out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    int64_t sum = 0;

    for (int i = 0; i < ADC_SAMPLES; i++) {

        int sample = 0;

        esp_err_t err = adc_oneshot_read(
            s_adc1_handle,
            channel,
            &sample
        );

        if (err != ESP_OK) {
            return err;
        }

        sum += sample;
    }

    int raw_average = (int)(sum / ADC_SAMPLES);

    *raw_out = raw_average;
    *mv_out = 0;

    /* Convertir a milivoltios */

    if (s_adc_cali_handle != NULL) {

        esp_err_t err = adc_cali_raw_to_voltage(
            s_adc_cali_handle,
            raw_average,
            mv_out
        );

        if (err != ESP_OK) {

            ESP_LOGW(TAG,
                     "No se pudo calibrar canal %d",
                     channel);

            *mv_out = 0;
        }
    }

    return ESP_OK;
}


/* ==========================================
   LEER TEMPERATURA DS18B20
   ========================================== */

static esp_err_t read_temperature(float *temperature)
{
    if (temperature == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (s_onewire_bus == NULL ||
        s_ds18b20_handle == NULL) {

        return ESP_ERR_NOT_FOUND;
    }

    /* Iniciar conversion de temperatura */

    esp_err_t err =
        ds18b20_trigger_temperature_conversion_for_all(
            s_onewire_bus
        );

    if (err != ESP_OK) {
        return err;
    }

    /* Obtener temperatura */

    err = ds18b20_get_temperature(
        s_ds18b20_handle,
        temperature
    );

    return err;
}


/* ==========================================
   LEER TODOS LOS SENSORES
   ========================================== */

esp_err_t cleanwave_sensors_read(
    cleanwave_sensor_data_t *data
)
{
    if (data == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    if (!s_adc_initialized) {
        return ESP_ERR_INVALID_STATE;
    }

    cleanwave_sensor_data_t result = {0};

    esp_err_t err;

    /* --------------------------------------
       SENSOR DE PH
       -------------------------------------- */

    err = read_adc_average(
        PH_ADC_CHANNEL,
        &result.ph_raw,
        &result.ph_mv
    );

    if (err != ESP_OK) return err;


    /* --------------------------------------
       SENSOR TDS
       -------------------------------------- */

    err = read_adc_average(
        TDS_ADC_CHANNEL,
        &result.tds_raw,
        &result.tds_mv
    );

    if (err != ESP_OK) return err;


    /* --------------------------------------
       SENSOR DE TURBIDEZ
       -------------------------------------- */

    err = read_adc_average(
        TURB_ADC_CHANNEL,
        &result.turbidity_raw,
        &result.turbidity_mv
    );

    if (err != ESP_OK) return err;


    /* --------------------------------------
       SENSOR DE TEMPERATURA
       -------------------------------------- */

    result.temperature_c = 0.0f;
    result.temperature_valid = false;

    if (s_ds18b20_handle != NULL) {

        err = read_temperature(&result.temperature_c);

        if (err == ESP_OK &&
            result.temperature_c >= -55.0f &&
            result.temperature_c <= 125.0f) {

            result.temperature_valid = true;

        }
        else {

            result.temperature_valid = false;

            ESP_LOGW(TAG,
                     "Error leyendo DS18B20: %s",
                     esp_err_to_name(err));
        }
    }


    /* --------------------------------------
       GUARDAR RESULTADOS
       -------------------------------------- */

    *data = result;


    /* --------------------------------------
       MOSTRAR DATOS EN LOG
       -------------------------------------- */

    ESP_LOGI(TAG,
             "PH RAW=%d (%d mV) | "
             "TDS RAW=%d (%d mV) | "
             "TURB RAW=%d (%d mV)",
             result.ph_raw,
             result.ph_mv,
             result.tds_raw,
             result.tds_mv,
             result.turbidity_raw,
             result.turbidity_mv);

    if (result.temperature_valid) {

        ESP_LOGI(TAG,
                 "TEMPERATURA: %.2f C",
                 result.temperature_c);
    }

    return ESP_OK;
}
