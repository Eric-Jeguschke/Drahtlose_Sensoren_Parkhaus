#include <WiFi.h>
#include <HTTPClient.h>

// --- Pin-Konfiguration ---
const int buttonPins[]     = {14, 27, 26, 25, 33}; // Parkplatzsensoren
const int motionSensorPin  = 34;                  // Bewegungssensor
const int ledsPins[]       = {19, 32};            // LEDs
const int buzzerPin        = 18;                  // Buzzer
const int nightModePin     = 13;                  // Nachtschalter

// --- WiFi ---
const char* ssid             = "Philip";
const char* password         = "philip22";
const char* webControllerIP  = "http://192.168.214.60";
const char* gateControllerIP = "http://192.168.214.152";

// --- Funktionen initilasieren ---
bool sendParkingData(bool alarm = false);

// --- Status ---
bool parkingStatus[5] = {false};
bool ledBlinkState = false;
bool motionDetected = false;
bool nightSwitchHeld = false;

void setup() {
  Serial.begin(115200);
  delay(1000);

  for (int i = 0; i < 5; i++) pinMode(buttonPins[i], INPUT_PULLUP);

  pinMode(motionSensorPin, INPUT);
  pinMode(nightModePin, INPUT_PULLUP);
  pinMode(ledsPins[0], OUTPUT);
  pinMode(ledsPins[1], OUTPUT);
  pinMode(buzzerPin, OUTPUT);

  digitalWrite(ledsPins[0], LOW);
  digitalWrite(ledsPins[1], LOW);

  connectWiFi();
}

void loop() {
  static unsigned long lastSend = 0;

  // Parkplatzstatus lesen
  for (int i = 0; i < 5; i++) {
    parkingStatus[i] = !digitalRead(buttonPins[i]);
  }

  // Bewegung und Nachtschalter prüfen
  motionDetected = (digitalRead(motionSensorPin) == HIGH);
  nightSwitchHeld = (digitalRead(nightModePin) == LOW);

  if (motionDetected && nightSwitchHeld) {
    Serial.println("Bewegung im Nachtmodus erkannt!");
    triggerAlarm();
  }

  // Bewegung oder alle 5 Sek. → Daten senden
  if (millis() - lastSend > 5000) {
    lastSend = millis();

    if (WiFi.status() == WL_CONNECTED) {
      sendParkingData();
      sendGateStatus();
    } else {
      Serial.println("WiFi getrennt – versuche Reconnect");
      connectWiFi();
    }
  }

}

void triggerAlarm() {
  sendParkingData(true);
  tone(buzzerPin, 100);
  while (digitalRead(nightModePin) == LOW) {
    ledBlinkState = !ledBlinkState;
    digitalWrite(ledsPins[0], ledBlinkState ? HIGH : LOW);
    digitalWrite(ledsPins[1], !ledBlinkState ? HIGH : LOW);
    delay(200);
  }
  disableAlarm();
}

void disableAlarm() {
  Serial.println("Alarm deaktiviert");
  noTone(buzzerPin);
  digitalWrite(ledsPins[0], LOW);
  digitalWrite(ledsPins[1], LOW);
  motionDetected = false;
}

void connectWiFi() {
  WiFi.disconnect(true);
  delay(1000);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.print("Verbinde mit WiFi");
  unsigned long startTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startTime < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\nVerbunden! IP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\nKeine Verbindung – Neustart");
    ESP.restart();
  }
}

void sendGateStatus() {
  bool allOccupied = true;
  for (int i = 0; i < 5; i++) {
    if (!parkingStatus[i]) {
      allOccupied = false;
      break;
    }
  }

  HTTPClient http;
  String url = String(gateControllerIP) + "/gate?status=" + (allOccupied ? "1" : "0");

  Serial.print("Sende Gate-Status: ");
  Serial.println(url);

  http.begin(url);
  http.setTimeout(5000);
  int httpCode = http.GET();

  if (httpCode > 0) {
    Serial.printf("HTTP Code: %d\n", httpCode);
    if (httpCode == HTTP_CODE_OK) {
      Serial.println("Antwort: " + http.getString());
    }
  } else {
    Serial.printf("HTTP Fehler: %s\n", http.errorToString(httpCode).c_str());
  }

  http.end();
}

bool sendParkingData(bool alarm) {
  HTTPClient http;
  String url = String(webControllerIP) + "/update";
  url += "?motion=" + String(motionDetected ? "1" : "0");
  url += "&parking=";

  for (int i = 0; i < 5; i++) {
    url += parkingStatus[i] ? "1" : "0";
  }

  if (alarm) {
    url += "&alarm=1";
  } else {
    url += "&alarm=0";
  }

  Serial.print("Sende Daten an: ");
  Serial.println(url);

  http.begin(url);
  http.setTimeout(5000);
  int httpCode = http.GET();

  if (httpCode > 0) {
    Serial.printf("HTTP Code: %d\n", httpCode);
    if (httpCode == HTTP_CODE_OK) {
      Serial.println("Antwort: " + http.getString());
    }
  } else {
    Serial.printf("HTTP Fehler: %s\n", http.errorToString(httpCode).c_str());
  }

  http.end();
  return httpCode == HTTP_CODE_OK;
}