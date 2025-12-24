# AI Safety Monitor for ESP32

This Python service acts as the intelligence layer for the ESP32 Environmental Monitor. It subscribes to sensor data via Adafruit IO MQTT, analyzes it using **Google Gemini 2.5 Flash**, and pushes a safety assessment to a Blynk dashboard.

## Features
- **Real-time Monitoring:** Listens for Temperature, Humidity, Gas, and Fire status updates.
- **AI Analysis:** Sends telemetry to Google Gemini to generate human-readable safety reports (e.g., "Warning: High gas levels detected!").
- **Dashboard Sync:** Pushes the AI's response to the Blynk mobile app.
- **LCD Feedback:** Updates a locally connected I2C LCD (if running on a Raspberry Pi or compatible host) with the safety status.

## Prerequisites
- Python 3.7+
- An Adafruit IO account (Free tier is sufficient).
- A Google Cloud Project with the Gemini API enabled.
- A Blynk project.

## Installation

1.  **Navigate to the directory:**
    ```bash
    cd ai_integration
    ```

2.  **Create a Virtual Environment (Optional but recommended):**
    ```bash
    python -m venv venv
    source venv/bin/activate  # On Windows: venv\Scripts\activate
    ```

3.  **Install Dependencies:**
    ```bash
    pip install -r requirements.txt
    ```

## Configuration

1.  Open `config.py`.
2.  Replace the placeholder strings with your actual API keys:
    - `ADAFRUIT_USERNAME` & `ADAFRUIT_KEY`
    - `BLYNK_AUTH_TOKEN`
    - `GEMINI_API_KEY`
3.  (Optional) Update `LCD_I2C_ADDR` if your LCD uses a different address (default is `0x27`).

## Usage

Run the script to start listening:

```bash
python ai_monitor.py
```

The script will:
1.  Connect to Adafruit IO MQTT.
2.  Wait for sensor data.
3.  Every ~5 seconds, consult Gemini and update the Blynk dashboard and local LCD.
