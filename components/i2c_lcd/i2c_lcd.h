#ifndef __I2C_LCD_H__
#define __I2C_LCD_H__

#include "esp_err.h"
#include "driver/i2c.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    i2c_port_t port;
    uint8_t address;
    uint8_t num_columns;
    uint8_t num_rows;
    uint8_t backlight;
} i2c_lcd_handle_t;

/**
 * @brief Initialize the LCD device.
 * 
 * @param handle Pointer to the LCD handle structure.
 * @return esp_err_t ESP_OK on success.
 */
esp_err_t i2c_lcd_init(i2c_lcd_handle_t *handle);

/**
 * @brief Write a string to the current cursor position.
 * 
 * @param handle Pointer to the LCD handle structure.
 * @param str Null-terminated string.
 * @return esp_err_t 
 */
esp_err_t i2c_lcd_write_string(i2c_lcd_handle_t *handle, const char *str);

/**
 * @brief Set the cursor position.
 * 
 * @param handle Pointer to the LCD handle structure.
 * @param col Column (0-based).
 * @param row Row (0-based).
 * @return esp_err_t 
 */
esp_err_t i2c_lcd_set_cursor(i2c_lcd_handle_t *handle, uint8_t col, uint8_t row);

/**
 * @brief Clear the display.
 * 
 * @param handle Pointer to the LCD handle structure.
 * @return esp_err_t 
 */
esp_err_t i2c_lcd_clear(i2c_lcd_handle_t *handle);

/**
 * @brief Control the backlight.
 * 
 * @param handle Pointer to the LCD handle structure.
 * @param enable true to turn on, false to turn off.
 * @return esp_err_t 
 */
esp_err_t i2c_lcd_backlight(i2c_lcd_handle_t *handle, bool enable);

#ifdef __cplusplus
}
#endif

#endif // __I2C_LCD_H__
