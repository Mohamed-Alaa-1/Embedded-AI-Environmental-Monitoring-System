# Edge Gateway Setup (Raspberry Pi 3)

This directory contains the software to turn a Raspberry Pi 3 into a **Level 4 IoT Edge Gateway**. It hosts a local MQTT broker to receive sensor data from the ESP32, runs a local AI model (Qwen2.5-0.5B) for safety assessments, and syncs the results to the Blynk Cloud.

## Prerequisites

*   Raspberry Pi 3 (or newer) with Raspberry Pi OS (Lite recommended).
*   Internet connection (for installation and Blynk sync).

## Step 1: System Setup

1.  **Update System:**
    ```bash
    sudo apt update && sudo apt upgrade -y
    ```

2.  **Install Mosquitto MQTT Broker:**
    The ESP32 sends data here.
    ```bash
    sudo apt install -y mosquitto mosquitto-clients
    sudo systemctl enable mosquitto
    sudo systemctl start mosquitto
    ```

3.  **Install Python & Build Tools:**
    Required for compiling `llama-cpp-python`.
    ```bash
    sudo apt install -y python3-pip python3-venv git build-essential cmake
    ```

## Step 2: Gateway Software Setup

1.  **Clone/Copy this project to the Pi.**

2.  **Set up a Virtual Environment:**
    ```bash
    cd edge_gateway
    python3 -m venv venv
    source venv/bin/activate
    ```

3.  **Install Python Dependencies:**
    *Note: Installing `llama-cpp-python` on a Pi can take time as it compiles the engine.*
    ```bash
    pip install -r requirements.txt
    ```

## Step 3: Download the AI Model

We use a "Quantized" version of Qwen2.5-0.5B to fit in the Pi's memory.

1.  **Download the GGUF file:**
    You can download it from Hugging Face using `wget`.
    ```bash
    wget https://huggingface.co/Qwen/Qwen2.5-0.5B-Instruct-GGUF/resolve/main/qwen2.5-0.5b-instruct-q4_k_m.gguf
    ```
2.  **Verify:** Ensure the file `qwen2.5-0.5b-instruct-q4_k_m.gguf` is in the `edge_gateway` folder.

## Step 4: Configuration

1.  **Edit `config.py`:**
    ```bash
    nano config.py
    ```
2.  **Update Credentials:**
    *   Set `BLYNK_AUTH_TOKEN` to your actual Blynk token.
    *   Ensure `MODEL_PATH` matches the downloaded file name.

## Step 5: Run the Gateway

```bash
python gateway_service.py
```

You should see:
> SLM Loaded Successfully!
> Connected to Local Broker...
> Listening for sensor data...

## Step 6: Update ESP32

1.  Find your Pi's IP address: `hostname -I`
2.  Open `main/main.c` in the ESP-IDF project.
3.  Update `MQTT_BROKER_URI` to your Pi's IP (e.g., `mqtt://192.168.1.15`).
4.  Re-flash the ESP32: `idf.py flash`.
