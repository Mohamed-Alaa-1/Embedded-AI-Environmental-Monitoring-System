# config.py

# ==============================================================================
# Configuration File
# ==============================================================================
# This file contains the API keys and credentials required for the project.
# PLEASE REPLACE THE PLACEHOLDERS BELOW WITH YOUR ACTUAL CREDENTIALS.
# ==============================================================================

# Adafruit IO Credentials
# Used for MQTT communication to send sensor data (Temperature, Humidity, Gas, Fire)
ADAFRUIT_USERNAME = "YOUR_ADAFRUIT_USERNAME"
ADAFRUIT_KEY      = "YOUR_ADAFRUIT_KEY"

# Blynk Credentials
# Used to update the mobile dashboard with the AI's safety assessment
BLYNK_AUTH_TOKEN  = "YOUR_BLYNK_TOKEN"

# Google Gemini API Key
# Used to generate the AI safety assessment based on sensor data
GEMINI_API_KEY    = "YOUR_GEMINI_API_KEY"

# LCD Configuration (Raspberry Pi/Host)
LCD_I2C_ADDR      = 0x27  # Common addresses: 0x27 or 0x3F
LCD_BACKLIGHT     = True
