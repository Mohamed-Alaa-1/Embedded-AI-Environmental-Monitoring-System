#include "flame_sensor.h"
#include "esp_log.h"

static const char *TAG = "flame_sensor";

/**
 * @brief Initialize the flame sensor GPIO.
 * 
 * Most flame sensor modules (KY-026, IR Flame) are:
 * - Open Collector / Open Drain: Need a pull-up resistor.
 * - Active Low: Output goes LOW (0V) when fire is detected.
 */
esp_err_t flame_sensor_init(gpio_num_t pin)
{
    esp_err_t err;
    
    // Configure GPIO
    gpio_config_t io_conf = {};
    io_conf.intr_type = GPIO_INTR_DISABLE;          // Disable interrupt (will be enabled in main if needed)
    io_conf.mode = GPIO_MODE_INPUT;                 // Set as input mode
    io_conf.pin_bit_mask = (1ULL << pin);           // Bit mask of the pin
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;   // Disable pull-down
    io_conf.pull_up_en = GPIO_PULLUP_ENABLE;        // Enable pull-up (Critical for Open Drain sensors)
    
    err = gpio_config(&io_conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure GPIO %d for flame sensor", pin);
        return err;
    }

    ESP_LOGI(TAG, "Flame Sensor initialized on GPIO %d", pin);
    return ESP_OK;
}

/**
 * @brief Check if a flame is detected.
 * 
 * Returns true if the sensor is triggered.
 * Note: Logic level depends on the specific module.
 */
bool flame_sensor_is_detected(gpio_num_t pin)
{
    // The previous user reported the logic was inverted (No Fire -> Buzzer ON).
    // This implies the sensor output is Active High (1 = Fire) or the previous wiring was different.
    // 
    // CURRENT LOGIC:
    // 1 (High) -> Flame Detected
    // 0 (Low)  -> No Flame
    //
    // If your sensor is Active Low (0 = Fire), change '== 1' to '== 0'.
    return gpio_get_level(pin) == 1;
}