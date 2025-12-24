import time
import sys
import os
import requests
import paho.mqtt.client as mqtt
from llama_cpp import Llama
import config

# ==========================================
# Global State
# ==========================================

sensor_data = {
    "temperature": 0.0,
    "humidity": 0.0,
    "gas": 0,
    "fire": 0
}

# ==========================================
# Model Loading
# ==========================================
print(f"Initializing Qwen2.5 SLM from: {config.MODEL_PATH}")
if not os.path.exists(config.MODEL_PATH):
    print(f"ERROR: Model file '{config.MODEL_PATH}' not found!")
    print("Please download the GGUF model and place it in this directory.")
    sys.exit(1)

try:
    # Initialize Llama.cpp with parameters suitable for Pi 3
    # n_ctx=2048: Context window
    # n_threads=4: Use all 4 cores of Pi 3
    llm = Llama(
        model_path=config.MODEL_PATH,
        n_ctx=2048,
        n_threads=4,
        verbose=False 
    )
    print("SLM Loaded Successfully!")
except Exception as e:
    print(f"Failed to load model: {e}")
    sys.exit(1)

def get_ai_assessment():
    """
    Generates a safety report using the local Qwen2.5 SLM.
    """
    # Construct prompt in ChatML format or simple instruct format usually works for Qwen
    # Qwen2.5 Instruct format: <|im_start|>system\n...\n<|im_end|>\n<|im_start|>user\n...\n<|im_end|>\n<|im_start|>assistant\n
    prompt = (
        f"<|im_start|>system\n"
        f"You are a Safety Officer. Analyze the telemetry. "
        f"Temp: {sensor_data['temperature']}C, Hum: {sensor_data['humidity']}%, "
        f"Gas: {'YES' if sensor_data['gas'] else 'NO'}, Fire: {'YES' if sensor_data['fire'] else 'NO'}. "
        f"If risk, warn briefly. If safe, say 'Safe'. Max 15 words.\n"
        f"<|im_end|>\n<|im_start|>user\nStatus report?\n<|im_end|>\n<|im_start|>assistant\n"
    )

    try:
        output = llm(
            prompt, 
            max_tokens=32, 
            stop=["<|im_end|>', "\n"],
            echo=False
        )
        return output['choices'][0]['text'].strip()
    except Exception as e:
        print(f"Inference Error: {e}")
        return "System Offline"

# ==========================================
# Blynk Integration
# ==========================================
def send_to_blynk(text, temp, hum, gas, fire):
    """
    Updates all Blynk Virtual Pins:
    V0: Temp, V1: Hum, V2: Gas, V3: Fire, V4: AI Text, V5: Air Status
    """
    try:
        # Batch update is efficient but let's do simple separate updates or one batch URL
        # We will use the Batch API style from the ESP code, but adapted for Python requests
        base_url = "http://blynk.cloud/external/api/batch/update"
        params = {
            "token": config.BLYNK_AUTH_TOKEN,
            "V0": temp,
            "V1": hum,
            "V2": int(gas),
            "V3": int(fire),
            "V4": text,
            "V5": "Bad_Air" if gas else "Good_Air"
        }
        
        r = requests.get(base_url, params=params)
        if r.status_code == 200:
            print(f"-> Synced with Cloud (Blynk)")
        else:
            print(f"Blynk Error: {r.status_code}")
    except Exception as e:
        print(f"Blynk Connect Error: {e}")

# ==========================================
# MQTT Handlers
# ==========================================
def on_connect(client, userdata, flags, rc):
    print(f"Connected to Local Broker (RC: {rc})")
    client.subscribe(f"{config.MQTT_TOPIC_PREFIX}#")

def on_message(client, userdata, msg):
    topic = msg.topic
    payload = msg.payload.decode()
    
    # Parse generic topics "sensors/temperature"
    key = topic.split('/')[-1]
    
    try:
        if key == "temperature":
            sensor_data["temperature"] = float(payload)
        elif key == "humidity":
            sensor_data["humidity"] = float(payload)
        elif key == "gas":
            sensor_data["gas"] = int(payload)
        elif key == "fire":
            sensor_data["fire"] = int(payload)
            
        # print(f"Update: {key} -> {payload}") # Debug
    except ValueError:
        pass

# ==========================================
# Main Service Loop
# ==========================================
if __name__ == "__main__":
    # Setup MQTT
    client = mqtt.Client()
    client.on_connect = on_connect
    client.on_message = on_message
    
    try:
        client.connect(config.MQTT_BROKER_ADDR, config.MQTT_BROKER_PORT, 60)
    except Exception as e:
        print(f"Could not connect to MQTT Broker at {config.MQTT_BROKER_ADDR}: {e}")
        print("Ensure Mosquitto is running.")
        sys.exit(1)

    client.loop_start()
    
    print("Edge Gateway Service Started.")
    print("Listening for sensor data and running AI inference...")

    try:
        while True:
            time.sleep(5) # Process every 5 seconds
            
            # Run Local Inference
            assessment = get_ai_assessment()
            print(f"[{time.strftime('%H:%M:%S')}] AI: {assessment}")
            
            # Sync to Cloud
            send_to_blynk(
                assessment, 
                sensor_data['temperature'], 
                sensor_data['humidity'], 
                sensor_data['gas'], 
                sensor_data['fire']
            )
            
    except KeyboardInterrupt:
        print("\nStopping Service...")
        client.loop_stop()
        sys.exit(0)
