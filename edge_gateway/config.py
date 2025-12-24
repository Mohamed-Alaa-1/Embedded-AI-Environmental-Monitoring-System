# config.py - Edge Gateway Configuration

# Blynk Credentials
# Used to update the mobile dashboard with the AI's safety assessment
BLYNK_AUTH_TOKEN  = "YOUR_BLYNK_AUTH_TOKEN"

# MQTT Configuration (Local Broker on Pi)
MQTT_BROKER_ADDR  = "localhost"
MQTT_BROKER_PORT  = 1883
MQTT_TOPIC_PREFIX = "sensors/"

# SLM Configuration
# Path to the quantized GGUF model file.
# You must download this file to the same directory or update the path.
# Recommended: Qwen2.5-0.5B-Instruct-Q4_K_M.gguf or Q8_0.gguf
MODEL_PATH        = "qwen2.5-0.5b-instruct-q4_k_m.gguf"
