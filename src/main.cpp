#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "DHT.h"

#define DHTPIN 15
#define DHTTYPE DHT22

// ---- WiFi ----
const char* ssid = "Wokwi-GUEST";
const char* password = "";

// ---- API ----
const char* API_URL = "https://greensense-backend-a9vw.onrender.com/api/SensorReadings";
const int SENSOR_ID = 1;

// ---- DHT ----
DHT dht(DHTPIN, DHTTYPE);

// как часто отправлять на бекенд (мс)
const unsigned long POST_INTERVAL_MS = 15000;
unsigned long lastPostMs = 0;

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.print("Connecting to WiFi");
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    tries++;
    if (tries > 40) { // ~20 сек
      Serial.println("\nWiFi connect timeout, restarting...");
      ESP.restart();
    }
  }
  Serial.println("\nWiFi connected!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
}

bool postReading(float temperature) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected, reconnecting...");
    connectWiFi();
  }

  WiFiClientSecure client;
  client.setInsecure(); // Render/HTTPS без проверки сертификата

  HTTPClient http;
  if (!http.begin(client, API_URL)) {
    Serial.println("HTTP begin() failed");
    return false;
  }

  http.addHeader("Content-Type", "application/json");

  // ВАЖНО: бекенд ожидает поле "value", а не "temperature"
  // Поэтому в "value" кладём температуру.
  String body =
    "{"
      "\"sensorId\":" + String(SENSOR_ID) + ","
      "\"value\":" + String(temperature, 2) +
    "}";

  int code = http.POST(body);
  String resp = http.getString();

  Serial.print("POST ");
  Serial.print(API_URL);
  Serial.print(" -> HTTP ");
  Serial.println(code);

  if (resp.length() > 0) {
    Serial.println("Response:");
    Serial.println(resp);
  }

  http.end();
  return (code >= 200 && code < 300);
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println("ESP32 + DHT22 started");
  dht.begin();

  connectWiFi();
}

void loop() {
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("DHT22 read error (NaN). Check wiring/pin.");
    delay(2000);
    return;
  }

  Serial.print("Temperature: ");
  Serial.print(temperature);
  Serial.print(" °C | Humidity: ");
  Serial.print(humidity);
  Serial.println(" %");

  unsigned long now = millis();
  if (now - lastPostMs >= POST_INTERVAL_MS) {
    lastPostMs = now;
    postReading(temperature); // отправляем только температуру в value
  }

  delay(2000);
}
