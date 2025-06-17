#include <WiFi.h>
#include <WebServer.h>

// WLAN-Daten
const char* ssid = "Philip";
const char* password = "philip22";

WebServer server(80);

// Parkstatus (5 PlÃ¤tze, '0' frei, '1' besetzt)
String parkingStatus = "00000";
bool motionDetected = false;
bool alarmActive = false;

void setup() {
  Serial.begin(115200);
  WiFi.begin(ssid, password);
  Serial.print("Verbinde mit WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nVerbunden! IP-Adresse: " + WiFi.localIP().toString());

  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/update", HTTP_GET, handleUpdate);
  server.on("/alarm", HTTP_GET, handleAlarm);

  server.begin();
  Serial.println("HTTP Server gestartet");
}

void loop() {
  server.handleClient();
}

void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
  <meta charset="UTF-8">
  <title>Parkhaus-Überwachung</title>
  <style>
    body {
      font-family: Arial, sans-serif;
      background-color: #f4f4f4;
      margin: 0;
      padding: 20px;
    }
    h1, h2 {
      text-align: center;
    }
    .parking-lot {
      display: grid;
      grid-template-columns: repeat(5, 80px);
      gap: 20px;
      justify-content: center;
      margin-top: 30px;
    }
    .spot {
      width: 80px;
      height: 120px;
      background-color: #c8e6c9;
      border: 2px solid #2e7d32;
      border-radius: 10px;
      text-align: center;
      line-height: 120px;
      font-weight: bold;
      color: #2e7d32;
      transition: all 0.3s ease;
    }
    .spot.occupied {
      background-color: #ffcdd2;
      border-color: #c62828;
      color: #c62828;
    }
    .status {
      text-align: center;
      margin-top: 40px;
      font-size: 1.2em;
    }
    .label {
      font-weight: bold;
    }
  </style>
  <script>
    function refreshStatus() {
      fetch('/status')
        .then(res => res.json())
        .then(data => {
          const park = data.parking;
          let html = '';
          for (let i = 0; i < park.length; i++) {
            html += `<div class="spot ${park[i] == '1' ? 'occupied' : ''}">P${i+1}</div>`;
          }
          document.getElementById("parkingLot").innerHTML = html;
          document.getElementById("motion").textContent = data.motion ? 'Ja' : 'Nein';
          document.getElementById("alarm").textContent = data.alarm ? 'Aktiv' : 'Inaktiv';
        });
    }
    setInterval(refreshStatus, 3000);
    window.onload = refreshStatus;
  </script>
</head>
<body>
  <h1>Parkhaus-Status</h1>
  <div class="parking-lot" id="parkingLot">
    <!-- Parkplätze werden hier eingefügt -->
  </div>
  <div class="status">
    <p><span class="label">Bewegung erkannt:</span> <span id="motion">?</span></p>
    <p><span class="label">Alarmstatus:</span> <span id="alarm">?</span></p>
  </div>
</body>
</html>
)rawliteral";

  server.send(200, "text/html", html);
}


void handleStatus() {
  String json = "{";
  json += "\"parking\":\"" + parkingStatus + "\",";
  json += "\"motion\":" + String(motionDetected ? "1" : "0") + ",";
  json += "\"alarm\":" + String(alarmActive ? "1" : "0");
  json += "}";
  server.send(200, "application/json", json);
}

void handleUpdate() {
  if (server.hasArg("parking")) {
    String p = server.arg("parking");
    if (p.length() == 5) {
      parkingStatus = p;
    }
  }
  if (server.hasArg("motion")) {
    motionDetected = (server.arg("motion") == "1");
  }
  server.send(200, "text/plain", "OK");
}

void handleAlarm() {
  alarmActive = true;
  server.send(200, "text/plain", "Alarm aktiviert");
  delay(5000);
  alarmActive = false;
}