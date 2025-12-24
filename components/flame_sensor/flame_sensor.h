#ifndef __FLAME_SENSOR_H__
#define __FLAME_SENSOR_H__

#include <driver/gpio.h>
#include <esp_err.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the flame sensor GPIO pin.
 * 
 * Configures the specified GPIO as an input with an internal pull-up enabled
 * (assuming the sensor output is open-collector or needs a default state).
 * Many modules output HIGH for no flame and LOW for flame, or vice versa.
 * 
 * @param pin GPIO number connected to the sensor's digital output (DO).
 * @return esp_err_t ESP_OK on success.
 */
esp_err_t flame_sensor_init(gpio_num_t pin);

/**
 * @brief Check if a flame is detected.
 * 
 * @param pin GPIO number connected to the sensor.
 * @return true if flame is detected, false otherwise.
 * 
 * @note This implementation assumes standard active-low sensors (Low = Flame Detected).
 *       If your sensor is active-high, you may need to invert the logic.
 */
bool flame_sensor_is_detected(gpio_num_t pin);

#ifdef __cplusplus
}
#endif

#endif // __FLAME_SENSOR_H__
