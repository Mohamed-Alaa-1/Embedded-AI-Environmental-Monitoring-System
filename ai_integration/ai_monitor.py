import time
import requests
from google import genai
from Adafruit_IO import MQTTClient
from RPLCD.i2c import CharLCD
import config

# ========================================== 
# Global State (Holds latest sensor values)
# ========================================== 
# We use a global dictionary to store the most recent readings received from MQTT.
# These values are updated asynchronously when messages arrive.
sensor_data = {
    "temperature": 0.0,
    "humidity": 0.0,
    "gas": 0,
    "fire": 0
}

# ========================================== 
# Setup LCD (Raspberry Pi)
# ========================================== 
lcd = None
try:
    # Initialize the I2C LCD using the address from config.py
    lcd = CharLCD('PCF8574', config.LCD_I2C_ADDR)
    lcd.backlight_enabled = config.LCD_BACKLIGHT
    lcd.clear()
    lcd.write_string("AI Monitor\nInitializing...")
    print(f"LCD Initialized at 0x{config.LCD_I2C_ADDR:X}")
except Exception as e:
    print(f"LCD Init Failed (Check connection/address): {e}")

def update_lcd(text):
    """
    Updates the 16x2 LCD with the provided text.
    Wraps text if it's too long.
    """
    if lcd is None:
        return

    try:
        lcd.clear()
        # Truncate to 32 chars max (16x2) to avoid errors, 
        # though RPLCD handles wrapping, simple truncation is safer for layout.
        # We replace newlines with spaces to keep it linear.
        clean_text = text.replace('\n', ' ')
        
        # Write to LCD (RPLCD handles simple wrapping)
        lcd.write_string(clean_text)
    except Exception as e:
        print(f"LCD Write Error: {e}")

# ========================================== 
# Setup Gemini AI
# ========================================== 
# Initialize the Google Gemini client using the API key from config.py
gemini_client = genai.Client(api_key=config.GEMINI_API_KEY)

def get_ai_assessment():
    """
    Sends current sensor data to Gemini and gets a short safety report.
    
    Returns:
        str: The AI's safety assessment text.
    """
    # Construct a prompt that includes the current sensor telemetry.
    # We ask the AI to act as a "Safety Officer".
    prompt = (
        f"You are an AI Safety Officer for a smart home. "
        f"Here is the current telemetry:\n"
        f"- Temperature: {sensor_data['temperature']} C\n"
        f"- Humidity: {sensor_data['humidity']} %\n"
        f"- Gas Sensor: {'DETECTED' if sensor_data['gas'] == 1 else 'Safe'}\n"
        f"- Fire Sensor: {'DETECTED' if sensor_data['fire'] == 1 else 'Safe'}\n\n"
        f"Analyze this data. If everything is normal, give a fun, brief remark (max 10 words). "
        f"If there is a risk (high gas, fire, or extreme heat), give a serious, short warning (max 15 words). "
        f"Do not include prefixes like 'Assessment:'."
    )
    
    try:
        # Call the Gemini 2.5 Flash model
        response = gemini_client.models.generate_content(
            model="gemini-2.5-flash",
            contents=prompt
        )
        return response.text.strip()
    except Exception as e:
        print(f"AI Error: {e}")
        return "AI Offline"

# ========================================== 
# Setup Blynk Connection
# ========================================== 
def send_to_blynk(text):
    """
    Sends the AI text to Blynk Virtual Pin V4 via HTTP API.
    """
    try:
        # URL encode the text just in case it contains special characters
        safe_text = requests.utils.quote(text)
        # Construct the Blynk HTTP API URL
        url = f"http://blynk.cloud/external/api/update?token={config.BLYNK_AUTH_TOKEN}&V4={safe_text}"
        
        # Send GET request to update the pin
        r = requests.get(url)
        if r.status_code == 200:
            print(f"-> Sent to Blynk: {text}")
        else:
            print(f"Error sending to Blynk: {r.status_code}")
    except Exception as e:
        print(f"Blynk Error: {e}")

# ========================================== 
# Setup Adafruit MQTT
# ========================================== 
def connected(client):
    """
    Callback fired when connected to Adafruit IO MQTT Broker.
    Subscribes to all relevant sensor feeds.
    """
    print("Connected to Adafruit IO! Listening for data...")
    # Subscribe to changes in sensor data feeds
    client.subscribe(f"{config.ADAFRUIT_USERNAME}/feeds/temperature")
    client.subscribe(f"{config.ADAFRUIT_USERNAME}/feeds/humidity")
    client.subscribe(f"{config.ADAFRUIT_USERNAME}/feeds/gas")
    client.subscribe(f"{config.ADAFRUIT_USERNAME}/feeds/fire")

def message(client, feed_id, payload):
    """
    Callback fired when an MQTT message is received.
    Parses the feed name and updates the global 'sensor_data' dictionary.
    """
    # Parse the feed name from the ID (e.g., "M_Alaa/feeds/temperature" -> "temperature")
    feed_name = feed_id.split('/')[-1]
    
    try:
        if feed_name == "temperature":
            sensor_data["temperature"] = float(payload)
        elif feed_name == "humidity":
            sensor_data["humidity"] = float(payload)
        elif feed_name == "gas":
            sensor_data["gas"] = int(payload)
        elif feed_name == "fire":
            sensor_data["fire"] = int(payload)
            
        print(f"Received {feed_name}: {payload}")
    except ValueError:
        print(f"Error parsing {feed_name}: {payload}")

# ========================================== 
# Main Loop
# ========================================== 
if __name__ == "__main__":
    # Initialize MQTT Client
    client = MQTTClient(config.ADAFRUIT_USERNAME, config.ADAFRUIT_KEY)
    client.on_connect = connected
    client.on_message = message
    client.connect()
    
    # Start a background thread to listen for MQTT messages
    # This keeps the main thread free for the AI processing loop
    client.loop_background()

    print("AI Monitor is running... (Press Ctrl+C to stop)")
    if lcd:
        update_lcd("AI Safety Sys\nWaiting Data...")

    while True:
        # 1. Wait for some data to accumulate (e.g., every 5 seconds)
        # In a real scenario, you might want this to be slower to save API quota
        time.sleep(5)
        
        # 2. Ask AI for an assessment based on the latest data
        print("Consulting Gemini...")
        ai_response = get_ai_assessment()
        
        # 3. Update LCD with the response
        update_lcd(ai_response)

        # 4. Update Blynk with the AI's response
        send_to_blynk(ai_response)

        # 5. Update Adafruit IO with the AI report (optional, for logging)
        try:
            client.publish("ai-report", ai_response)
            print(f"-> Sent to Adafruit: {ai_response}")
        except Exception as e:
            print(f"Adafruit Publish Error: {e}")