#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <Wire.h>
#include <ClosedCube_SHT31D.h>
#include <WiFiClientSecure.h>

ClosedCube_SHT31D sht30;

const char* ssid = "<wifi_name>";
const char* password = "<wifi_password>";

// Discord webhook URL
const char* discordWebhookUrl ="";

// Google Apps Script URL
const char* googleScriptUrl = "";

// Timer variables for 1-minute intervals
unsigned long previousMillis = 0;
const unsigned long interval = 30000; // 1 minutes

WiFiClientSecure client;

void setup() {
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("Starting ESP8266 Environmental Monitor with Dual System...");
  
  Wire.begin(D2, D1); // SDA=D2, SCL=D1
  Serial.println("I2C initialized");
  
  // Initialize SHT30 temperature/humidity sensor
  if (sht30.begin(0x44) != SHT3XD_NO_ERROR) {
    Serial.println("Failed to initialize SHT30 sensor!");
  } else {
    Serial.println("SHT30 sensor initialized successfully");
  }
  
  // Configure analog pin for soil moisture sensor
  pinMode(A0, INPUT);
  Serial.println("Soil moisture sensor configured");
  
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(1000);
    Serial.print(".");
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected successfully!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nFailed to connect to WiFi!");
    return;
  }
  
  // Skip SSL certificate verification
  client.setInsecure();
  Serial.println("Setup complete! Starting monitoring cycle...");
  readAndSendSensorData();
}

void loop() {
  unsigned long currentMillis = millis();
  
  // Check if 5 minutes have passed since last reading
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;
    readAndSendSensorData();
  }
  
  // Small delay to prevent excessive CPU usage
  delay(1000);
}

void readAndSendSensorData() {
  Serial.println("=== Reading sensors and sending data ===");
  
  // Check WiFi connection status
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected! Attempting to reconnect...");
    WiFi.begin(ssid, password);
    delay(5000);
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("Failed to reconnect to WiFi - skipping this cycle");
      return;
    }
    Serial.println("WiFi reconnected successfully");
  }
  
  // Read temperature and humidity from SHT30 sensor
  Serial.println("Reading SHT30 sensor...");
  SHT31D result = sht30.readTempAndHumidity(
    SHT3XD_REPEATABILITY_HIGH,
    SHT3XD_MODE_CLOCK_STRETCH,
    100
  );
  
  // Check for sensor reading errors
  if (result.error != SHT3XD_NO_ERROR) {
    Serial.print("SHT30 read error: ");
    Serial.println(result.error);
    return;
  }
  
  float temperature = result.t;
  float humidity = result.rh;
  
  // Validate sensor readings
  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("Invalid sensor readings - skipping this cycle");
    return;
  }
  
  // Read soil moisture level (0-1023 range)
  int soilMoisture = analogRead(A0);
  
  // Get current timestamp (you might want to use NTP for accurate time)
  unsigned long timestamp = millis();
  
  // Display readings to serial monitor
  Serial.printf("🌡 Temperature: %.2f°C\n", temperature);
  Serial.printf("💧 Humidity: %.2f%%\n", humidity);
  Serial.printf("🌱 Soil Moisture: %d\n", soilMoisture);
  
  // Send to Discord (for real-time monitoring)
  sendToDiscord(temperature, humidity, soilMoisture);
  
  // Send to Google Sheets (for long-term storage and analysis)
  sendToGoogleSheets(temperature, humidity, soilMoisture, timestamp);
  
  Serial.println("=== Cycle complete ===\n");
}

void sendToDiscord(float temp, float humidity, int soil) {
  // Prepare Discord message with sensor data
  String message = String("❁°˖᧓⎯ “ /ᐠ - ˕ -マ ” ⎯᧔") +
                   "\\n🌡 Temperature: " + String(temp, 2) + 
                   "°C\\n💧 Humidity: " + String(humidity, 2) + 
                   "%\\n🌱 Soil Moisture: " + String(soil) +
                   "\\n" + String("⠀⠀⠀°=︶꒦꒷♡꒷꒦︶=°");
  
  String payload = "{\"content\": \"" + message + "\"}";
  
  // Send data to Discord webhook
  HTTPClient http;
  http.begin(client, discordWebhookUrl);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(10000);
  
  Serial.println("Sending data to Discord...");
  int httpCode = http.POST(payload);
  
  if (httpCode > 0) {
    if (httpCode == 200 || httpCode == 204 || httpCode == 302) {
      Serial.println("✅ Discord: Data sent successfully!" + String(httpCode));
    } else {
      Serial.println("❌ Discord: Webhook returned error " + String(httpCode));
    }
  } else {
    Serial.println("❌ Discord: HTTP request failed");
  }
  
  http.end();
}

void sendToGoogleSheets(float temp, float humidity, int soil, unsigned long timestamp) {
  // Prepare data for Google Sheets
  // Format: temperature,humidity,soilMoisture,timestamp
  String data = String(temp, 2) + "," + String(humidity, 2) + "," + String(soil) + "," + String(timestamp);
  
  // Send data to Google Apps Script
  HTTPClient http;
  http.begin(client, googleScriptUrl);
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  http.setTimeout(15000); // Longer timeout for Google Sheets
  
  Serial.println("Sending data to Google Sheets...");
  int httpCode = http.POST("data=" + data);
  
  if (httpCode > 0) {
    if (httpCode == 200) {
      Serial.println("✅ Google Sheets: Data sent successfully!");
    } else {
      Serial.println("❌ Google Sheets: Error " + String(httpCode));
      String response = http.getString();
      Serial.println("Response: " + response);
    }
  } else {
    Serial.println("❌ Google Sheets: HTTP request failed");
  }
  
  http.end();
}
