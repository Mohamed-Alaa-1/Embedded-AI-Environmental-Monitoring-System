#ifndef __MQ135_H__
#define __MQ135_H__

#include <esp_err.h>
#include <esp_adc/adc_oneshot.h>
#include <esp_adc/adc_cali.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Handle for the MQ135 driver instance.
 */
typedef struct mq135_context_t *mq135_handle_t;

/**
 * @brief Configuration structure for MQ135.
 */
typedef struct {
    adc_unit_t unit;            /*!< ADC unit (e.g., ADC_UNIT_1) */
    adc_channel_t channel;      /*!< ADC channel (e.g., ADC_CHANNEL_6) */
    adc_atten_t atten;          /*!< ADC attenuation (e.g., ADC_ATTEN_DB_11) */
} mq135_config_t;

/**
 * @brief Initialize the MQ135 sensor driver.
 * 
 * This function initializes the ADC unit and channel specified in the configuration.
 * It also attempts to initialize the calibration scheme (Curve Fitting or Line Fitting)
 * if supported by the chip.
 * 
 * @param[in] config Pointer to the configuration structure.
 * @param[out] ret_handle Pointer to return the driver handle.
 * @return esp_err_t ESP_OK on success.
 */
esp_err_t mq135_init(const mq135_config_t *config, mq135_handle_t *ret_handle);

/**
 * @brief Deinitialize the MQ135 sensor driver.
 * 
 * Frees resources (ADC unit handle, calibration handle).
 * 
 * @param[in] handle Driver handle to deinitialize.
 * @return esp_err_t ESP_OK on success.
 */
esp_err_t mq135_deinit(mq135_handle_t handle);

/**
 * @brief Read the raw ADC value from the sensor.
 * 
 * @param[in] handle Driver handle.
 * @param[out] raw_out Pointer to store the raw value.
 * @return esp_err_t ESP_OK on success.
 */
esp_err_t mq135_read_raw(mq135_handle_t handle, int *raw_out);

/**
 * @brief Read the calibrated voltage from the sensor in millivolts.
 * 
 * @param[in] handle Driver handle.
 * @param[out] voltage_out Pointer to store the voltage (mV).
 * @return esp_err_t ESP_OK on success.
 */
esp_err_t mq135_read_voltage(mq135_handle_t handle, int *voltage_out);

/**
 * @brief Calculate the current sensor resistance (Rs).
 * 
 * @param[in] handle Driver handle.
 * @param[out] rs_out Pointer to store the calculated resistance (kOhm).
 * @return esp_err_t ESP_OK on success.
 */
esp_err_t mq135_get_resistance(mq135_handle_t handle, float *rs_out);

/**
 * @brief Set the R0 (Clean Air Resistance) value.
 * 
 * @param[in] handle Driver handle.
 * @param[in] r0 The new R0 value to use for PPM calculations.
 * @return esp_err_t ESP_OK on success.
 */
esp_err_t mq135_set_r0(mq135_handle_t handle, float r0);

/**
 * @brief Get the current R0 value.
 * 
 * @param[in] handle Driver handle.
 * @param[out] r0_out Pointer to store the current R0 value.
 * @return esp_err_t ESP_OK on success.
 */
esp_err_t mq135_get_r0(mq135_handle_t handle, float *r0_out);

/**
 * @brief Calculate PPM (Parts Per Million) estimate.
 * 
 * Uses the standard MQ135 formula: PPM = A * (Rs/R0)^B
 * 
 * @param[in] handle Driver handle.
 * @param[out] ppm_out Pointer to store the calculated PPM.
 * @return esp_err_t ESP_OK on success.
 */
esp_err_t mq135_get_ppm(mq135_handle_t handle, float *ppm_out);

#ifdef __cplusplus
}
#endif

#endif // __MQ135_H__
