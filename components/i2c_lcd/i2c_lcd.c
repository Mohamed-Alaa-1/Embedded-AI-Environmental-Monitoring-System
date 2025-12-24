#include "i2c_lcd.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_rom_sys.h"
#include <string.h>

static const char *TAG = "i2c_lcd";

// ============================================================================
// LCD Commands & Flags (HD44780 Standard)
// ============================================================================
#define LCD_CLEARDISPLAY 0x01
#define LCD_RETURNHOME 0x02
#define LCD_ENTRYMODESET 0x04
#define LCD_DISPLAYCONTROL 0x08
#define LCD_CURSORSHIFT 0x10
#define LCD_FUNCTIONSET 0x20
#define LCD_SETCGRAMADDR 0x40
#define LCD_SETDDRAMADDR 0x80

// Entry Mode
#define LCD_ENTRYLEFT 0x02
#define LCD_ENTRYSHIFTINCREMENT 0x01

// Display Control
#define LCD_DISPLAYON 0x04
#define LCD_CURSORON 0x02
#define LCD_BLINKON 0x01

// Function Set
#define LCD_4BITMODE 0x00
#define LCD_2LINE 0x08
#define LCD_5x8DOTS 0x00

// Backlight & Control Bits (PCF8574 specific)
#define LCD_BACKLIGHT 0x08
#define LCD_NOBACKLIGHT 0x00

#define LCD_ENABLE_BIT 0x04 // Enable pulse
#define LCD_RW_BIT 0x02     // Read/Write (0 = Write)
#define LCD_RS_BIT 0x01     // Register Select (0 = Command, 1 = Data)

// ============================================================================
// I2C Low-Level Helpers
// ============================================================================

static esp_err_t i2c_lcd_write_byte(i2c_lcd_handle_t *handle, uint8_t val)
{
    // Create a link command for the I2C Master driver
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    // Send Address + Write Bit
    i2c_master_write_byte(cmd, (handle->address << 1) | I2C_MASTER_WRITE, true);
    // Send Data (including backlight bit)
    i2c_master_write_byte(cmd, val | handle->backlight, true);
    i2c_master_stop(cmd);
    
    // Execute
    esp_err_t ret = i2c_master_cmd_begin(handle->port, cmd, 1000 / portTICK_PERIOD_MS);
    i2c_cmd_link_delete(cmd);
    return ret;
}

// Pulse the Enable bit to latch data
static esp_err_t i2c_lcd_pulse_enable(i2c_lcd_handle_t *handle, uint8_t val)
{
    esp_err_t ret;
    ret = i2c_lcd_write_byte(handle, val | LCD_ENABLE_BIT); // Enable HIGH
    if (ret != ESP_OK) return ret;
    esp_rom_delay_us(1); // Wait > 450ns
    ret = i2c_lcd_write_byte(handle, val & ~LCD_ENABLE_BIT); // Enable LOW
    esp_rom_delay_us(50); // Wait > 37us
    return ret;
}

// Write 4 bits (Nibble) to the LCD
static esp_err_t i2c_lcd_write_nibble(i2c_lcd_handle_t *handle, uint8_t nibble, uint8_t mode)
{
    // PCF8574 wiring: P4-P7 are connected to D4-D7 of LCD
    // We mask the nibble to top 4 bits and OR with mode bits (RS, RW)
    uint8_t val = (nibble & 0xF0) | mode;
    return i2c_lcd_pulse_enable(handle, val);
}

// Send a full byte as two nibbles
static esp_err_t i2c_lcd_send(i2c_lcd_handle_t *handle, uint8_t value, uint8_t mode)
{
    uint8_t high_nibble = value & 0xF0;
    uint8_t low_nibble = (value << 4) & 0xF0;
    esp_err_t ret;
    
    ret = i2c_lcd_write_nibble(handle, high_nibble, mode);
    if (ret != ESP_OK) return ret;
    ret = i2c_lcd_write_nibble(handle, low_nibble, mode);
    return ret;
}

static esp_err_t i2c_lcd_command(i2c_lcd_handle_t *handle, uint8_t value)
{
    return i2c_lcd_send(handle, value, 0); // RS = 0 for Command
}

static esp_err_t i2c_lcd_data(i2c_lcd_handle_t *handle, uint8_t value)
{
    return i2c_lcd_send(handle, value, LCD_RS_BIT); // RS = 1 for Data
}

// ============================================================================
// Public API
// ============================================================================

esp_err_t i2c_lcd_init(i2c_lcd_handle_t *handle)
{
    handle->backlight = LCD_BACKLIGHT; // Default on

    // Wait for LCD to power up
    vTaskDelay(50 / portTICK_PERIOD_MS);

    // Initialization sequence for 4-bit mode (Magic Sequence)
    // See HD44780 datasheet for "Initializing by Instruction" (4-bit)
    i2c_lcd_write_nibble(handle, 0x30, 0);
    vTaskDelay(5 / portTICK_PERIOD_MS);
    i2c_lcd_write_nibble(handle, 0x30, 0);
    vTaskDelay(1 / portTICK_PERIOD_MS);
    i2c_lcd_write_nibble(handle, 0x30, 0);
    vTaskDelay(1 / portTICK_PERIOD_MS);
    i2c_lcd_write_nibble(handle, 0x20, 0); // Set to 4-bit mode

    // Configure Display
    i2c_lcd_command(handle, LCD_FUNCTIONSET | LCD_4BITMODE | LCD_2LINE | LCD_5x8DOTS);
    i2c_lcd_command(handle, LCD_DISPLAYCONTROL | LCD_DISPLAYON | LCD_CURSORON | LCD_BLINKON);
    i2c_lcd_command(handle, LCD_CLEARDISPLAY);
    vTaskDelay(2 / portTICK_PERIOD_MS);
    i2c_lcd_command(handle, LCD_ENTRYMODESET | LCD_ENTRYLEFT | LCD_ENTRYSHIFTINCREMENT);

    // Turn off cursor/blink by default, just keep display on
    i2c_lcd_command(handle, LCD_DISPLAYCONTROL | LCD_DISPLAYON);

    ESP_LOGI(TAG, "LCD Initialized at address 0x%02x", handle->address);
    return ESP_OK;
}

esp_err_t i2c_lcd_write_string(i2c_lcd_handle_t *handle, const char *str)
{
    while (*str) {
        i2c_lcd_data(handle, (uint8_t)*str);
        str++;
    }
    return ESP_OK;
}

esp_err_t i2c_lcd_set_cursor(i2c_lcd_handle_t *handle, uint8_t col, uint8_t row)
{
    // Memory offsets for 16x2 and 20x4 displays
    int row_offsets[] = {0x00, 0x40, 0x14, 0x54};
    if (row > handle->num_rows) row = handle->num_rows - 1;
    return i2c_lcd_command(handle, LCD_SETDDRAMADDR | (col + row_offsets[row]));
}

esp_err_t i2c_lcd_clear(i2c_lcd_handle_t *handle)
{
    esp_err_t ret = i2c_lcd_command(handle, LCD_CLEARDISPLAY);
    vTaskDelay(2 / portTICK_PERIOD_MS); // Clear takes long time (>1.52ms)
    return ret;
}

esp_err_t i2c_lcd_backlight(i2c_lcd_handle_t *handle, bool enable)
{
    handle->backlight = enable ? LCD_BACKLIGHT : LCD_NOBACKLIGHT;
    return i2c_lcd_write_byte(handle, handle->backlight);
}