#include <stdio.h>
#include <string.h>
#include <math.h> // For fabs
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <freertos/event_groups.h>
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "driver/i2c.h"
#include "nvs_flash.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "mqtt_client.h"
#include "esp_http_client.h"
#include "esp_pm.h" // Power Management

// Components
#include "dht.h"
#include "flame_sensor.h"
#include "mq135.h"
#include "i2c_lcd.h"
#include "driver/ledc.h"

// Secrets
#include "secrets.h"

// ====================================================
// System Configuration & Pin Definitions
// ====================================================
static const char *TAG = "PWR_SYS";

// -- Task Priorities --
#define PRIO_ALARM          6
#define PRIO_SENSORS        5
#define PRIO_UI             4
#define PRIO_CLOUD          3

// -- Stack Sizes --
#define STACK_SENSORS       4096
#define STACK_ALARM         2048
#define STACK_UI            4096
#define STACK_CLOUD         6144

// -- Hardware Pins --
#define BUZZER_PIN          GPIO_NUM_18
#define I2C_SDA_PIN         GPIO_NUM_21
#define I2C_SCL_PIN         GPIO_NUM_22
#define LCD_ADDR            0x27
#define DHT_PIN             GPIO_NUM_16
#define FLAME_PIN           GPIO_NUM_5
#define MQ135_PIN           GPIO_NUM_4

// -- Power Policy Config --
#define LCD_TIMEOUT_SEC     60      // Turn off backlight after 60s of "Safe" state
#define WIFI_PWR_MODE       WIFI_PS_MIN_MODEM // Beacon monitoring mode

// ====================================================
// RTOS Objects & Shared Data
// ====================================================
#define EVENT_BIT_FIRE      (1 << 0)
#define EVENT_BIT_GAS       (1 << 1)
#define EVENT_BIT_WIFI      (1 << 2)
#define EVENT_BIT_MQTT      (1 << 3)
#define EVENT_BIT_ACTIVITY  (1 << 4) // Used to wake UI

static EventGroupHandle_t g_sys_events;
static SemaphoreHandle_t  g_data_mutex;

typedef struct {
    float temp;
    float humidity;
    bool  gas_detected;
    bool  flame_detected;
} sensor_store_t;

static sensor_store_t g_sensor_data = {0};
static esp_mqtt_client_handle_t g_mqtt_client = NULL;

// ====================================================
// Driver: Buzzer (PWM)
// ====================================================
static void buzzer_init(void) {
    ledc_timer_config_t ledc_timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num  = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_13_BIT,
        .freq_hz    = 1000,
        .clk_cfg    = LEDC_AUTO_CLK
    };
    ledc_timer_config(&ledc_timer);

    ledc_channel_config_t ledc_channel = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = LEDC_CHANNEL_0,
        .timer_sel  = LEDC_TIMER_0,
        .intr_type  = LEDC_INTR_DISABLE,
        .gpio_num   = BUZZER_PIN,
        .duty       = 0,
        .hpoint     = 0
    };
    ledc_channel_config(&ledc_channel);
}

static void buzzer_set(int freq, int duty) {
    ledc_set_freq(LEDC_LOW_SPEED_MODE, LEDC_TIMER_0, freq);
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

// ====================================================
// Power Management Setup
// ====================================================
void system_power_config(void) {
#if CONFIG_PM_ENABLE
    // Configure Dynamic Frequency Scaling (DFS)
    // CPU will drop frequency when idle (in vTaskDelay)
    esp_pm_config_esp32_t pm_config = {
        .max_freq_mhz = 240,
        .min_freq_mhz = 80, // Keep at 80MHz to ensure stable I2C/APB periphs
        .light_sleep_enable = true // Allow automatic light sleep
    };
    ESP_ERROR_CHECK(esp_pm_configure(&pm_config));
    ESP_LOGI(TAG, "Power Management: DFS & Light Sleep Enabled");
#else
    ESP_LOGW(TAG, "Power Management: CONFIG_PM_ENABLE not set in sdkconfig");
#endif
}

// ====================================================
// Task: Alarm Manager (Critical)
// ====================================================
void task_alarm_manager(void *pvParameters) {
    buzzer_init();
    const int ON_DUTY = 4095; 
    bool toggle = false;

    while (1) {
        EventBits_t bits = xEventGroupWaitBits(
            g_sys_events, 
            EVENT_BIT_FIRE | EVENT_BIT_GAS, 
            pdFALSE, pdFALSE, pdMS_TO_TICKS(100)
        );

        if (bits & (EVENT_BIT_FIRE | EVENT_BIT_GAS)) {
            // Signal Activity to wake LCD
            xEventGroupSetBits(g_sys_events, EVENT_BIT_ACTIVITY);
        }

        if (bits & EVENT_BIT_FIRE) {
            buzzer_set(3000, ON_DUTY);
        } 
        else if (bits & EVENT_BIT_GAS) {
            toggle = !toggle;
            buzzer_set(2000, toggle ? ON_DUTY : 0);
        } 
        else {
            buzzer_set(1000, 0);
        }
    }
}

// ====================================================
// Task: Sensor Acquisition
// ====================================================
void task_sensor_acquisition(void *pvParameters) {
    flame_sensor_init(FLAME_PIN);
    
    gpio_config_t mq_conf = {
        .pin_bit_mask = (1ULL << MQ135_PIN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&mq_conf);

    TickType_t last_wake_time = xTaskGetTickCount();
    const TickType_t interval = pdMS_TO_TICKS(100);
    uint8_t dht_counter = 0;

    // Track previous values to wake UI on significant change
    float last_temp = 0;

    while (1) {
        // Fast polling
        bool fire = flame_sensor_is_detected(FLAME_PIN);
        bool gas  = (gpio_get_level(MQ135_PIN) == 0);

        if (fire) xEventGroupSetBits(g_sys_events, EVENT_BIT_FIRE);
        else xEventGroupClearBits(g_sys_events, EVENT_BIT_FIRE);

        if (gas) xEventGroupSetBits(g_sys_events, EVENT_BIT_GAS);
        else xEventGroupClearBits(g_sys_events, EVENT_BIT_GAS);

        // Slow polling
        float temp = 0, hum = 0;
        bool update_dht = false;

        dht_counter++;
        if (dht_counter >= 20) { // 2 Seconds
            dht_counter = 0;
            if (dht_read_float_data(DHT_TYPE_DHT11, DHT_PIN, &hum, &temp) == ESP_OK) {
                update_dht = true;
                
                // Wake LCD if temp changes by > 0.5C
                if (fabs(temp - last_temp) > 0.5) {
                    xEventGroupSetBits(g_sys_events, EVENT_BIT_ACTIVITY);
                    last_temp = temp;
                }
            }
        }

        xSemaphoreTake(g_data_mutex, portMAX_DELAY);
        g_sensor_data.flame_detected = fire;
        g_sensor_data.gas_detected = gas;
        if (update_dht) {
            g_sensor_data.temp = temp;
            g_sensor_data.humidity = hum;
        }
        xSemaphoreGive(g_data_mutex);

        vTaskDelayUntil(&last_wake_time, interval);
    }
}

// ====================================================
// Task: UI Controller (Always Awake)
// ====================================================
void task_ui_controller(void *pvParameters) {
    i2c_lcd_handle_t lcd = { .port = I2C_NUM_0, .address = LCD_ADDR, .num_columns = 16, .num_rows = 2 };
    i2c_lcd_init(&lcd);
    i2c_lcd_clear(&lcd);
    i2c_lcd_backlight(&lcd, true);

    char buf[17];
    int page_idx = 0;
    int refresh_counter = 0;
    
    sensor_store_t local_data;

    while (1) {
        // Check Events
        EventBits_t bits = xEventGroupGetBits(g_sys_events);
        
        // Ensure backlight is on (just in case)
        i2c_lcd_backlight(&lcd, true);

        // --- ALERT RENDER ---
        if (bits & EVENT_BIT_FIRE) {
            i2c_lcd_set_cursor(&lcd, 0, 0);
            i2c_lcd_write_string(&lcd, "!! FIRE ALERT !!");
            i2c_lcd_set_cursor(&lcd, 0, 1);
            i2c_lcd_write_string(&lcd, "EVACUATE NOW!   ");
            
            // Flash Backlight for visual warning
            i2c_lcd_backlight(&lcd, (refresh_counter % 2 == 0));
            refresh_counter++;
            vTaskDelay(pdMS_TO_TICKS(200)); 
            continue;
        }

        // --- NORMAL RENDER ---
        xSemaphoreTake(g_data_mutex, portMAX_DELAY);
        local_data = g_sensor_data;
        xSemaphoreGive(g_data_mutex);

        // Toggle Pages every 3 seconds (30 * 100ms)
        if (refresh_counter++ > 30) {
            refresh_counter = 0;
            page_idx = !page_idx;
            i2c_lcd_clear(&lcd);
        }

        if (page_idx == 0) {
            snprintf(buf, 17, "Temp: %.1fC", local_data.temp);
            i2c_lcd_set_cursor(&lcd, 0, 0);
            i2c_lcd_write_string(&lcd, buf);

            snprintf(buf, 17, "Hum : %.1f%%", local_data.humidity);
            i2c_lcd_set_cursor(&lcd, 0, 1);
            i2c_lcd_write_string(&lcd, buf);
        } else {
            snprintf(buf, 17, "Gas: %s", local_data.gas_detected ? "DETECTED!" : "Safe");
            i2c_lcd_set_cursor(&lcd, 0, 0);
            i2c_lcd_write_string(&lcd, buf);

            snprintf(buf, 17, "Sys: %s", (bits & EVENT_BIT_WIFI) ? "Online" : "Offline");
            i2c_lcd_set_cursor(&lcd, 0, 1);
            i2c_lcd_write_string(&lcd, buf);
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// ====================================================
// Task: Cloud Gateway
// ====================================================
// ... (Remains largely same, but benefits from WiFi Power Save)
static void mqtt_event_cb(void *args, esp_event_base_t base, int32_t id, void *data) {
    if (id == MQTT_EVENT_CONNECTED) xEventGroupSetBits(g_sys_events, EVENT_BIT_MQTT);
    else if (id == MQTT_EVENT_DISCONNECTED) xEventGroupClearBits(g_sys_events, EVENT_BIT_MQTT);
}

void task_cloud_gateway(void *pvParameters) {
    xEventGroupWaitBits(g_sys_events, EVENT_BIT_WIFI, pdFALSE, pdTRUE, portMAX_DELAY);
    
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = "mqtt://io.adafruit.com",
        .broker.address.port = 1883,
        .credentials.username = AIO_USERNAME,
        .credentials.authentication.password = AIO_KEY,
    };
    g_mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(g_mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_cb, NULL);
    esp_mqtt_client_start(g_mqtt_client);

    esp_http_client_config_t http_cfg = {
        .url = "http://blynk.cloud",
        .method = HTTP_METHOD_GET,
        .timeout_ms = 5000,
    };
    esp_http_client_handle_t http_client = esp_http_client_init(&http_cfg);

    char topic[128];
    char payload[16];
    char url_buf[512];
    int loop_sec = 0;

    while (1) {
        sensor_store_t data;
        xSemaphoreTake(g_data_mutex, portMAX_DELAY);
        data = g_sensor_data;
        xSemaphoreGive(g_data_mutex);

        if (loop_sec % 5 == 0) {
            snprintf(url_buf, sizeof(url_buf), 
                "http://blynk.cloud/external/api/batch/update?token=%s&V0=%.1f&V1=%.1f&V2=%d&V3=%d",
                BLYNK_AUTH_TOKEN, data.temp, data.humidity, data.gas_detected, data.flame_detected);
            
            esp_http_client_set_url(http_client, url_buf);
            esp_err_t err = esp_http_client_perform(http_client);
            if (err == ESP_OK) esp_http_client_close(http_client);
        }

        if (loop_sec % 15 == 0) {
            if (xEventGroupGetBits(g_sys_events) & EVENT_BIT_MQTT) {
                #define PUB_FEED(feed, fmt, val) \
                    snprintf(topic, sizeof(topic), "%s/feeds/%s", AIO_USERNAME, feed); \
                    snprintf(payload, sizeof(payload), fmt, val); \
                    esp_mqtt_client_publish(g_mqtt_client, topic, payload, 0, 1, 0);

                PUB_FEED("temperature", "%.2f", data.temp);
                PUB_FEED("humidity", "%.2f", data.humidity);
                PUB_FEED("gas", "%d", data.gas_detected);
                PUB_FEED("fire", "%d", data.flame_detected);
            }
        }

        loop_sec++;
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// ====================================================
// Init & Main
// ====================================================
static void wifi_cb(void* arg, esp_event_base_t base, int32_t id, void* data) {
    if (id == WIFI_EVENT_STA_START) {
        // Apply Power Save Mode *after* start
        esp_wifi_set_ps(WIFI_PWR_MODE);
        esp_wifi_connect();
    }
    else if (id == WIFI_EVENT_STA_DISCONNECTED) {
        esp_wifi_connect();
        xEventGroupClearBits(g_sys_events, EVENT_BIT_WIFI);
    } else if (id == IP_EVENT_STA_GOT_IP) {
        xEventGroupSetBits(g_sys_events, EVENT_BIT_WIFI);
    }
}

void app_main(void) {
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // 1. Configure System Power
    system_power_config();

    g_sys_events = xEventGroupCreate();
    g_data_mutex = xSemaphoreCreateMutex();

    i2c_config_t i2c_conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = I2C_SDA_PIN, .scl_io_num = I2C_SCL_PIN,
        .sda_pullup_en = GPIO_PULLUP_ENABLE, .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000
    };
    i2c_param_config(I2C_NUM_0, &i2c_conf);
    i2c_driver_install(I2C_NUM_0, I2C_MODE_MASTER, 0, 0, 0);

    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_cb, NULL, NULL);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_cb, NULL, NULL);
    
    wifi_config_t wifi_config = {
        .sta = { .ssid = WIFI_SSID, .password = WIFI_PASS, .threshold.authmode = WIFI_AUTH_WPA2_PSK }
    };
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();

    // Start Tasks
    xTaskCreate(task_alarm_manager, "alarm", STACK_ALARM, NULL, PRIO_ALARM, NULL);
    xTaskCreate(task_sensor_acquisition, "sensors", STACK_SENSORS, NULL, PRIO_SENSORS, NULL);
    xTaskCreate(task_ui_controller, "ui", STACK_UI, NULL, PRIO_UI, NULL);
    xTaskCreate(task_cloud_gateway, "cloud", STACK_CLOUD, NULL, PRIO_CLOUD, NULL);
    
    ESP_LOGI(TAG, "System Started with Green Power Policy");
}
