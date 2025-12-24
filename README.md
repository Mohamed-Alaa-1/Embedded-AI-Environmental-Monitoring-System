# ESP32 AI-Enhanced Environmental Monitor

## Project Overview
This project is an advanced IoT Environmental Monitor and Safety System. It uses an ESP32 to collect real-time data from various sensors (Temperature, Humidity, Gas/Air Quality, Fire) and displays it locally on an LCD while syncing with cloud platforms (Adafruit IO, Blynk). 

A unique feature is the **AI Integration**: a companion Python script runs on a host machine, listens to the sensor data via MQTT, and uses **Google's Gemini 2.5 Flash** model to generate human-readable safety assessments, which are then pushed to the user's Blynk dashboard.

## Architecture

### 1. Embedded Firmware (ESP32 / C)
The core system runs on the ESP32 using the **ESP-IDF** framework and **FreeRTOS**.
*   **Sensor Acquisition:** Dedicated tasks read from DHT11, MQ135, and Flame sensors.
*   **Local Feedback:** An I2C LCD displays real-time values and triggers a visual "FIRE ALERT" interrupt if a flame is detected.
*   **Connectivity:**
    *   **MQTT (Adafruit IO):** Publishes raw sensor data (Temp, Hum, Gas, Fire status).
    *   **HTTP (Blynk):** Updates virtual pins for mobile monitoring.

### 2. AI Integration (Python)
A separate service (`ai_integration/ai_monitor.py`) acts as the intelligence layer.
*   **Input:** Subscribes to Adafruit IO MQTT feeds to receive the ESP32's telemetry.
*   **Processing:** Sends data to the **Gemini API** with a prompt to act as a "Safety Officer".
*   **Output:** Pushes the AI's concise safety report (e.g., "Everything looks good!") to the Blynk app.

## Hardware & Pin Configuration

| Component | ESP32 Pin | Function |
| :--- | :--- | :--- |
| **DHT11** | GPIO 16 | Temperature & Humidity |
| **Flame Sensor** | GPIO 5 | Fire Detection (Active Low) |
| **MQ135** | GPIO 34 | Air Quality (Analog ADC1_CH6) |
| **I2C LCD** | GPIO 21 (SDA), 22 (SCL) | Visual Display (Addr: 0x27) |

*Note: See `PIN_MAPPING.md` for detailed wiring instructions.*

## Directory Structure

*   `main/`: Core ESP32 firmware source code.
    *   `main.c`: Application entry point, FreeRTOS tasks, and logic.
    *   `secrets.h`: Credentials for WiFi, MQTT, and Blynk (Git-ignored).
*   `components/`: Custom drivers for sensors and LCD.
*   `ai_integration/`: Python host software for AI features.
    *   `ai_monitor.py`: Main script connecting MQTT, Gemini, and Blynk.
    *   `config.py`: API keys and configuration for the Python script.
*   `managed_components/`: Dependencies managed by the IDF Component Manager (e.g., `esp-idf-lib`).

## Setup & Usage

### 1. Firmware Setup (ESP32)
1.  **Prerequisites:** Install ESP-IDF v5.x.
2.  **Configuration:**
    *   Ensure `main/secrets.h` exists (copy from a template or create new) with your WiFi and API credentials.
    *   Check `idf.py menuconfig` if you need to change serial ports or flash settings.
3.  **Build & Flash:**
    ```bash
    idf.py build
    idf.py -p <PORT> flash monitor
    ```

### 2. AI Integration Setup (Host)
1.  **Prerequisites:** Python 3.x.
2.  **Install Dependencies:**
    ```bash
    cd ai_integration
    pip install -r requirements.txt
    ```
3.  **Configuration:**
    *   Open `ai_integration/config.py` and enter your `GEMINI_API_KEY`, `ADAFRUIT_IO` credentials, and `BLYNK_AUTH_TOKEN`.
4.  **Run:**
    ```bash
    python ai_monitor.py
    ```

## Key Development Commands

*   **Build Firmware:** `idf.py build`
*   **Flash Firmware:** `idf.py -p COMx flash` (Replace COMx with your port)
*   **Monitor Serial Output:** `idf.py monitor`
*   **Clean Project:** `idf.py fullclean`
## Local AI model
*   in case you want to run local LLM  please refer to `/edge_gateway`

## Troubleshooting
*   **LCD not showing text?** Check the I2C address in `main.c` (`0x27` vs `0x3F`) and adjust the contrast potentiometer on the back of the LCD.
*   **Blynk Error 400?** Ensure the URL encoding in `blynk_publish_task` handles spaces correctly (currently replaced with underscores).
*   **AI Script Fails?** Verify `ai_integration/config.py` has valid API keys and that the ESP32 is successfully publishing to Adafruit IO first.
