#include <Wire.h>
#include <WiFi.h>
#include <WebServer.h>  // Wichtig: Diesen Header einbinden
#include <HTTPClient.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// Pins
#define ECHO_RECHTS 13
#define TRIG_RECHTS 12
#define ECHO_LINKS 27
#define TRIG_LINKS 26
#define ROT 2
#define GELB 4
#define GRUEN 5
#define BUZZER 23

#define MAX_AUTOS 10
#define abstandLimit 15  // cm Abstand zum Erkennen

// WebServer-Instanz erstellen (Port 80)
WebServer server(80);  // <-- Diese Zeile war im Originalcode nicht vorhanden!

// WiFi - Anpassen!
const char* ssid = "Philip";
const char* password = "philip22";
const char* webControllerIP = "http://192.168.82.60";

unsigned long previousNoteTime = 0;
int currentNote = 0;
bool isMusicPlaying = false;

int autos = 0;
bool schrankeZu = false;

int full = 0;

void handleGateRequest() {
  if (server.hasArg("status")) {  // Überprüfe, ob der Parameter "status" vorhanden ist
    String statusValue = server.arg("status");  // Wert des "status"-Parameters lesen
    full = statusValue.toInt();  // <-- Korrektur: statusValue in int umwandeln
    Serial.println("Empfangener Status: " + statusValue);

    if (statusValue == "1") {
      // Hier kannst du Aktionen ausführen, wenn status=1 empfangen wird
      Serial.println("Status ist 1 - Aktion ausführen");
      server.send(200, "text/plain", "OK - Status 1 empfangen");
    } else {
      server.send(200, "text/plain", "OK - Status empfangen, aber nicht 1");
    }
  } else {
    server.send(400, "text/plain", "Fehler: Status-Parameter fehlt");
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(TRIG_RECHTS, OUTPUT);
  pinMode(ECHO_RECHTS, INPUT);
  pinMode(TRIG_LINKS, OUTPUT);
  pinMode(ECHO_LINKS, INPUT);

  pinMode(ROT, OUTPUT);
  pinMode(GELB, OUTPUT);
  pinMode(GRUEN, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  Wire.begin(21, 22);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.clearDisplay();
  display.display();

  // WiFi sicher initialisieren
  WiFi.disconnect(true);
  delay(1000);
  WiFi.mode(WIFI_STA);
  
  Serial.print("Verbinde mit WiFi");
  WiFi.begin(ssid, password);
  
  unsigned long startTime = millis();
  while(WiFi.status() != WL_CONNECTED && millis() - startTime < 15000) {
    delay(500);
    Serial.print(".");
  }
  
  if(WiFi.status() == WL_CONNECTED) {
    Serial.printf("\nVerbunden! IP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println("\nKeine WiFi-Verbindung!");
    ESP.restart(); // Neu starten bei Verbindungsfehlern
  }

  // Definiere die Route für /gate
  server.on("/gate", handleGateRequest);
  // Starte den Server
  server.begin();
  Serial.println("HTTP Server gestartet");

  updateAnzeige();
}

long messAbstand(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);
  long dauer = pulseIn(echoPin, HIGH, 100000); // 100ms Timeout
  return dauer * 0.034 / 2;
}

long messAbstandFiltered(int trigPin, int echoPin) {
  long werte[5];
  for(int i=0; i<5; i++) {
    werte[i] = messAbstand(trigPin, echoPin);
    delay(10);
  }
  // Einfache Sortierung
  for(int i=0; i<4; i++) {
    for(int j=i+1; j<5; j++) {
      if(werte[j] < werte[i]) {
        long temp = werte[i];
        werte[i] = werte[j];
        werte[j] = temp;
      }
    }
  }
  return werte[2]; // Median
}

void updateAnzeige() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.print("Autos: ");
  display.println(autos);

  if (autos < MAX_AUTOS) {
    display.println("Schranke: Offen");
    schrankeZu = false;
    isMusicPlaying = false; // Musik stoppen
    noTone(BUZZER); // Sicherheitshalber Buzzer ausschalten
  } else {
    display.println("Schranke: Zu");
    if (!schrankeZu) {
      isMusicPlaying = true; // Musik starten
      schrankeZu = true;
    }
  }

  display.display();
  digitalWrite(GRUEN, autos < 5);
  digitalWrite(GELB, autos == 5);
  digitalWrite(ROT, autos >= MAX_AUTOS);
}

void updateElevatorMusic() {
  if (!isMusicPlaying) return;

  int melody[] = {
    262, 196, 196, 220, 196, 0, 247, 262,
    294, 294, 294, 294, 330, 294, 262, 262,
    262, 294, 330, 349, 392, 440, 494, 523
  };
  int noteDurations[] = {
    200, 200, 200, 200, 200, 200, 200, 200,
    200, 200, 200, 200, 200, 200, 200, 200,
    200, 200, 200, 200, 200, 200, 200, 200
  };

  unsigned long currentTime = millis();

  if (currentTime - previousNoteTime >= (noteDurations[currentNote] * 1.3)) {
    if (melody[currentNote] == 0) {
      noTone(BUZZER);
    } else {
      tone(BUZZER, melody[currentNote], noteDurations[currentNote]);
    }
    
    currentNote++;
    if (currentNote >= sizeof(melody) / sizeof(melody[0])) {
      currentNote = 0; // Wieder von vorne beginnen
    }
    
    previousNoteTime = currentTime;
  }
}

void loop() {
  long abstandLinks = messAbstandFiltered(TRIG_LINKS, ECHO_LINKS);
  long abstandRechts = messAbstandFiltered(TRIG_RECHTS, ECHO_RECHTS);
  Serial.println(abstandLinks);
  Serial.println(abstandRechts);

  server.handleClient();

  // Auto fährt REIN: links zuerst, dann rechts, während links noch aktiv
  if (abstandLinks < abstandLimit) {
    while (abstandLinks < abstandLimit) {
      abstandLinks = messAbstandFiltered(TRIG_LINKS, ECHO_LINKS);
      abstandRechts = messAbstandFiltered(TRIG_RECHTS, ECHO_RECHTS);

      if (abstandLinks >= abstandLimit) break; // linke Hand weg → Abbruch

      if (abstandRechts < abstandLimit) {
        if (autos < MAX_AUTOS) {
          autos++;
          Serial.println("🚗 Auto REIN");
          Serial.println(abstandLinks);
          Serial.println(abstandRechts);
          tone(BUZZER, 1000, 150);
          updateAnzeige();
        }
        while (messAbstandFiltered(TRIG_LINKS, ECHO_LINKS) < abstandLimit || messAbstandFiltered(TRIG_RECHTS, ECHO_RECHTS) < abstandLimit) {
          if (messAbstandFiltered(TRIG_LINKS, ECHO_LINKS) < abstandLimit && messAbstandFiltered(TRIG_RECHTS, ECHO_RECHTS) > abstandLimit) {
            autos--;
            updateAnzeige();
            break;
          }
          delay(50); // Warte bis beide frei
        }
        break;
      }
      delay(50);
    }
  }

  // Auto fährt RAUS: rechts zuerst, dann links, während rechts noch aktiv
  else if (abstandRechts < abstandLimit) {
    while (abstandRechts < abstandLimit) {
      abstandRechts = messAbstandFiltered(TRIG_RECHTS, ECHO_RECHTS);
      abstandLinks = messAbstandFiltered(TRIG_LINKS, ECHO_LINKS);

      if (abstandRechts >= abstandLimit) break; // rechte Hand weg → Abbruch

      if (abstandLinks < abstandLimit) {
        if (autos > 0) {
          autos--;
          Serial.println("🚗 Auto RAUS");
          Serial.println(abstandLinks);
          Serial.println(abstandRechts);
          tone(BUZZER, 800, 150);
          updateAnzeige();
        }
        while (messAbstandFiltered(TRIG_LINKS, ECHO_LINKS) < abstandLimit || messAbstandFiltered(TRIG_RECHTS, ECHO_RECHTS) < abstandLimit) {
          if (messAbstandFiltered(TRIG_LINKS, ECHO_LINKS) > abstandLimit && messAbstandFiltered(TRIG_RECHTS, ECHO_RECHTS) < abstandLimit) {
            autos++;
            updateAnzeige();
            break;
          }
          delay(50); // Warte bis beide wieder frei
        }
        break;
      }
      delay(50);
    }
  }

  updateElevatorMusic();

  delay(100); // Ruhezeit zwischen Durchgängen
}
