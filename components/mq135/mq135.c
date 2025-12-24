#include "mq135.h"
#include <esp_log.h>
#include <stdlib.h>
#include <math.h>
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"

static const char *TAG = "mq135";

// ============================================================================
// Internal State
// ============================================================================
struct mq135_context_t {
    adc_oneshot_unit_handle_t adc_handle;
    adc_cali_handle_t cali_handle;
    mq135_config_t config;
    bool do_calibration;
    float r0; // R0: Resistance of the sensor in clean air
};

// ============================================================================
// Initialization
// ============================================================================
esp_err_t mq135_init(const mq135_config_t *config, mq135_handle_t *ret_handle)
{
    esp_err_t ret;
    struct mq135_context_t *ctx = (struct mq135_context_t *)calloc(1, sizeof(struct mq135_context_t));
    if (!ctx) {
        return ESP_ERR_NO_MEM;
    }
    
    ctx->config = *config;
    ctx->do_calibration = false;
    ctx->r0 = 76.63f; // Default R0 value (calibrated for Clean Air)

    // 1. Init ADC Unit
    adc_oneshot_unit_init_cfg_t init_config = {
        .unit_id = config->unit,
    };
    ret = adc_oneshot_new_unit(&init_config, &ctx->adc_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ADC Unit Init failed");
        free(ctx);
        return ret;
    }

    // 2. Config ADC Channel
    adc_oneshot_chan_cfg_t chan_config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = config->atten,
    };
    ret = adc_oneshot_config_channel(ctx->adc_handle, config->channel, &chan_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ADC Channel Config failed");
        adc_oneshot_del_unit(ctx->adc_handle);
        free(ctx);
        return ret;
    }

    // 3. Calibration Init (Optional but recommended)
    // ESP32 ADC is non-linear. Calibration schemes (Line/Curve fitting) correct this.
#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    ESP_LOGI(TAG, "calibration scheme version is %s", "Line Fitting");
    adc_cali_line_fitting_config_t cali_config = {
        .unit_id = config->unit,
        .atten = config->atten,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .default_vref = 1100,
    };
    ret = adc_cali_create_scheme_line_fitting(&cali_config, &ctx->cali_handle);
#elif ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    ESP_LOGI(TAG, "calibration scheme version is %s", "Curve Fitting");
    adc_cali_curve_fitting_config_t cali_config = {
        .unit_id = config->unit,
        .atten = config->atten,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    ret = adc_cali_create_scheme_curve_fitting(&cali_config, &ctx->cali_handle);
#else
    ESP_LOGW(TAG, "No calibration scheme supported");
    ret = ESP_ERR_NOT_SUPPORTED;
#endif

    if (ret == ESP_OK) {
        ctx->do_calibration = true;
    } else if (ret == ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGW(TAG, "Calibration scheme not supported, skipping calibration");
    } else {
        ESP_LOGE(TAG, "Calibration creation failed");
    }

    *ret_handle = ctx;
    ESP_LOGI(TAG, "MQ135 initialized on Unit %d Channel %d", config->unit, config->channel);
    return ESP_OK;
}

esp_err_t mq135_deinit(mq135_handle_t handle)
{
    if (!handle) return ESP_ERR_INVALID_ARG;

    if (handle->do_calibration) {
#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
        adc_cali_delete_scheme_line_fitting(handle->cali_handle);
#elif ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
        adc_cali_delete_scheme_curve_fitting(handle->cali_handle);
#endif
    }
    adc_oneshot_del_unit(handle->adc_handle);
    free(handle);
    return ESP_OK;
}

// ============================================================================
// Readings & Physics
// ============================================================================

esp_err_t mq135_read_raw(mq135_handle_t handle, int *raw_out)
{
    if (!handle || !raw_out) return ESP_ERR_INVALID_ARG;
    return adc_oneshot_read(handle->adc_handle, handle->config.channel, raw_out);
}

esp_err_t mq135_read_voltage(mq135_handle_t handle, int *voltage_out)
{
    if (!handle || !voltage_out) return ESP_ERR_INVALID_ARG;

    int raw = 0;
    esp_err_t ret = mq135_read_raw(handle, &raw);
    if (ret != ESP_OK) return ret;

    if (handle->do_calibration) {
        // Use the calibration handle to convert Raw -> Voltage (mV)
        return adc_cali_raw_to_voltage(handle->cali_handle, raw, voltage_out);
    } else {
        // Fallback linear approximation (Max ADC = 3.3V)
        *voltage_out = raw * 3300 / 4095;
        return ESP_OK;
    }
}

esp_err_t mq135_get_resistance(mq135_handle_t handle, float *rs_out)
{
    if (!handle || !rs_out) return ESP_ERR_INVALID_ARG;

    int adc_voltage_mv = 0;
    esp_err_t ret = mq135_read_voltage(handle, &adc_voltage_mv);
    if (ret != ESP_OK) return ret;

    // The MQ135 is a variable resistor (Rs) in series with a load resistor (RL).
    // Vout = Vcc * (RL / (Rs + RL))
    // Solving for Rs:
    // Rs = (Vcc * RL / Vout) - RL
    
    const float VOLTAGE_DIVIDER_RATIO = 0.5f; // Adjust if you have a voltage divider before ADC
    const float RL_VALUE = 10.0f;             // Load Resistor Value in kOhms (usually 10k or 1k)

    float adc_voltage_v = adc_voltage_mv / 1000.0f;
    float sensor_voltage_v = adc_voltage_v / VOLTAGE_DIVIDER_RATIO;

    if (sensor_voltage_v <= 0.01f) {
        *rs_out = 0.0f; // Avoid division by zero
        return ESP_OK;
    }
    
    // Rs calculation
    float rs = (5.0f - sensor_voltage_v) * RL_VALUE / sensor_voltage_v;
    *rs_out = rs;
    
    return ESP_OK;
}

esp_err_t mq135_set_r0(mq135_handle_t handle, float r0)
{
    if (!handle) return ESP_ERR_INVALID_ARG;
    handle->r0 = r0;
    return ESP_OK;
}

esp_err_t mq135_get_r0(mq135_handle_t handle, float *r0_out)
{
    if (!handle || !r0_out) return ESP_ERR_INVALID_ARG;
    *r0_out = handle->r0;
    return ESP_OK;
}

esp_err_t mq135_get_ppm(mq135_handle_t handle, float *ppm_out)
{
    if (!handle || !ppm_out) return ESP_ERR_INVALID_ARG;

    float rs = 0.0f;
    esp_err_t ret = mq135_get_resistance(handle, &rs);
    if (ret != ESP_OK) return ret;

    // PPM Calculation
    // PPM = A * (Rs/R0)^B
    // A and B are constants derived from the datasheet sensitivity curve for CO2/Gas.
    const float CO2_PARAM_A = 110.47f;
    const float CO2_PARAM_B = -2.862f;
    
    float ratio = rs / handle->r0;
    
    if (ratio <= 0) {
        *ppm_out = 0.0f;
        return ESP_OK;
    }

    *ppm_out = CO2_PARAM_A * pow(ratio, CO2_PARAM_B);

    ESP_LOGD(TAG, "Rs: %.2f k | R0: %.2f k | Ratio: %.2f | PPM: %.2f", 
             rs, handle->r0, ratio, *ppm_out);

    return ESP_OK;
}
