#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>
#include <ArduinoJson.h>
#include "secrets.h"

// Hardware configuration
#define DHT_PIN 15
#define LDR_PIN 34

// Device configuration
const char* DEVICE_ID = "esp32-env-01";
const char* MQTT_TOPIC = "capstone/environment/esp32-env-01/telemetry";

DHTesp dhtSensor;

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

unsigned long lastPublish = 0;
const unsigned long PUBLISH_INTERVAL = 5000;

// Connect ESP32 to Wi-Fi
void connectWiFi() {
  Serial.print("Connecting to WiFi");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

// Connect to MQTT broker
void connectMQTT() {
  while (!mqttClient.connected()) {
    Serial.print("Connecting to MQTT...");

    String clientId = String(DEVICE_ID) + "-" +
                      String((uint32_t)ESP.getEfuseMac(), HEX);

    bool connected;

    if (strlen(MQTT_USER) > 0) {
      connected = mqttClient.connect(
        clientId.c_str(),
        MQTT_USER,
        MQTT_PASSWORD
      );
    } else {
      connected = mqttClient.connect(clientId.c_str());
    }

    if (connected) {
      Serial.println("Connected!");
    } else {
      Serial.print("Failed, state: ");
      Serial.println(mqttClient.state());
      delay(2000);
    }
  }
}

// Read sensors and publish JSON telemetry
void publishSensorData() {
  TempAndHumidity data = dhtSensor.getTempAndHumidity();

  if (isnan(data.temperature) || isnan(data.humidity)) {
    Serial.println("DHT22 sensor read failed!");
    return;
  }

  int rawLight = analogRead(LDR_PIN);

  // Convert ADC reading to percentage
  float lightPercent = (rawLight / 4095.0) * 100.0;

  StaticJsonDocument<256> doc;

  doc["device_id"] = DEVICE_ID;
  doc["temperature_c"] = data.temperature;
  doc["humidity_pct"] = data.humidity;
  doc["light_pct"] = lightPercent;
  doc["uptime_s"] = millis() / 1000;
  doc["timestamp_ms"] = millis();

  char payload[256];
  size_t length = serializeJson(doc, payload, sizeof(payload));

  bool published = mqttClient.publish(
    MQTT_TOPIC,
    (const uint8_t*)payload,
    length,
    true
  );

  Serial.println("\n----- SENSOR DATA -----");
  Serial.print("Temperature: ");
  Serial.print(data.temperature);
  Serial.println(" °C");

  Serial.print("Humidity: ");
  Serial.print(data.humidity);
  Serial.println(" %");

  Serial.print("Light: ");
  Serial.print(lightPercent);
  Serial.println(" %");

  Serial.print("MQTT publish: ");
  Serial.println(published ? "SUCCESS" : "FAILED");

  Serial.println(payload);
}

void setup() {
  Serial.begin(115200);

  dhtSensor.setup(DHT_PIN, DHTesp::DHT22);
  analogReadResolution(12);

  connectWiFi();

  mqttClient.setServer(MQTT_HOST, MQTT_PORT);
  mqttClient.setBufferSize(512);

  connectMQTT();

  Serial.println("\nSmart Environmental Monitoring Started!");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }

  if (!mqttClient.connected()) {
    connectMQTT();
  }

  mqttClient.loop();

  unsigned long now = millis();

  if (now - lastPublish >= PUBLISH_INTERVAL) {
    lastPublish = now;
    publishSensorData();
  }
}
