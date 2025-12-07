#include <WiFi.h>
#include <HTTPClient.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>

// ================== WIFI CONFIG ===================
const char* ssid = "POCO F3";
const char* password = "Ansontay7";

// Your Google Apps Script Web App URL
String GOOGLE_SCRIPT_URL = "https://script.google.com/macros/s/AKfycbykz2-YYRXZ82yeICES4vzkLfzZ5OzMbmJ4VDMOEwVIYstrwURtG83v-GaCQ6RYVe1Tog/exec";

// ================== SENSORS =======================
Adafruit_BME280 bme;  // I2C BME280

#define TRIG_PIN 5
#define ECHO_PIN 18

// Send interval
const unsigned long SEND_INTERVAL = 10000;  // 10 seconds
unsigned long lastSend = 0;

// ===================================================

void setup() {
  Serial.begin(115200);
  delay(200);

  // Setup Ultrasonic
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  // Setup BME280
  if (!bme.begin(0x76)) {
    Serial.println("BME280 not found at 0x76, trying 0x77...");
    if (!bme.begin(0x77)) {
      Serial.println("BME280 NOT FOUND. STOPPING.");
      while (1) delay(1000);
    }
  }

  // Connect WiFi
  connectWiFi();
}

void connectWiFi() {
  Serial.print("Connecting to WiFi...");
  WiFi.begin(ssid, password);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 15000) {
    Serial.print(".");
    delay(500);
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi connected!");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWiFi connection failed.");
  }
}

float readUltrasonicCM() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(3);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000);  // 30ms timeout
  if (duration == 0) return NAN;

  return duration * 0.034 / 2.0;
}

bool checkValid(float v, float minVal, float maxVal) {
  return !(isnan(v) || v < minVal || v > maxVal);
}

void sendToGoogle(float t, float h, float p, float d) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi lost. Reconnecting...");
    connectWiFi();
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("Reconnect failed. Skipping send.");
      return;
    }
  }

  HTTPClient http;
  String url = GOOGLE_SCRIPT_URL +
               "?temperature=" + String(t, 2) +
               "&humidity=" + String(h, 2) +
               "&pressure=" + String(p, 2) +
               "&distance=" + String(d, 2);

  Serial.println("Sending to Google Sheets...");
  Serial.println(url);

  http.begin(url);
  int httpCode = http.GET();

  if (httpCode > 0) {
    String payload = http.getString();
    Serial.printf("Response Code: %d\n", httpCode);
    Serial.println(payload);
  } else {
    Serial.printf("Send Failed: %s\n", http.errorToString(httpCode).c_str());
  }

  http.end();
}

void loop() {
  unsigned long now = millis();
  if (now - lastSend < SEND_INTERVAL) return;
  lastSend = now;

  // Read sensors
  float temperature = bme.readTemperature();
  float humidity = bme.readHumidity();
  float pressure_bar = bme.readPressure() / 100000.0F; // Pa → bar
  float distance = readUltrasonicCM();

  Serial.println("======== SENSOR DATA ========");
  Serial.printf("Temp      : %.2f °C\n", temperature);
  Serial.printf("Humidity  : %.2f %%\n", humidity);
  Serial.printf("Pressure  : %.2f bar\n", pressure_bar);
  Serial.printf("Distance  : %.2f cm\n", distance);
  Serial.println("==============================");

  // Validate sensor values
  if (!checkValid(temperature, -40, 80)) return;
  if (!checkValid(humidity, 0, 100)) return;
  if (!checkValid(pressure_bar, 0.5, 1.5)) return;
  if (isnan(distance)) distance = -1; // If ultrasound fails → send -1

  // Send to Google Sheets
  sendToGoogle(temperature, humidity, pressure_bar, distance);
}
