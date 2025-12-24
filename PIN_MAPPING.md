# Hardware Pin Mapping

This document outlines the GPIO connections used in the implementation. Ensure your hardware is wired according to this table for the firmware to function correctly.

| Component | Pin Name | GPIO Pin (ESP32) | Function / Notes |
| :--- | :--- | :--- | :--- |
| **DHT11 Sensor** | DATA | **GPIO 16** | Temperature & Humidity Sensor Data (Requires Pull-up) |
| **Flame Sensor** | DO (Digital Out) | **GPIO 5** | Flame Detection (Active Low usually) |
| **MQ135 Gas Sensor** | DO (Digital Out) | **GPIO 34** | Gas Detection Threshold (Active Low typically) |
| **I2C LCD (1602)** | SDA | **GPIO 21** | I2C Serial Data |
| **I2C LCD (1602)** | SCL | **GPIO 22** | I2C Serial Clock |
| **Buzzer** | + / SIG | **GPIO 18** | Active/Passive Buzzer (PWM) |

## Detailed Wiring Guide

### DHT11 Temperature & Humidity Sensor
*   **VCC**: 3.3V or 5V (Check module specs)
*   **GND**: GND
*   **DATA**: GPIO 16

### Flame Sensor (IR)
*   **VCC**: 3.3V or 5V
*   **GND**: GND
*   **D0**: GPIO 5 (Digital Output)
*   *Note: Adjust the potentiometer on the module to set the sensitivity threshold.*

### MQ135 Gas Sensor
*   **VCC**: 5V
*   **GND**: GND
*   **DO**: GPIO 34 (Digital Output)
*   *Note: Use the potentiometer on the MQ135 module to set the sensitivity threshold.*

### I2C LCD 1602 Display
*   **VCC**: 5V (Most 1602 LCDs require 5V)
*   **GND**: GND
*   **SDA**: GPIO 21
*   **SCL**: GPIO 22
*   *Note: If the display doesn't show text, adjust the potentiometer on the I2C backpack to set the contrast.*

### Buzzer
*   **VCC/Positive**: GPIO 18 (or VCC if using a transistor driver with GPIO 18 as Base)
*   **GND/Negative**: GND
*   *Note: For a simple piezo buzzer, connecting directly between GPIO 18 and GND is usually fine. For louder/active buzzers, use a transistor driver.*
