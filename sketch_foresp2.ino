#include <WiFi.h>
#include <WebServer.h>

const char* ssid = "ESP_Security_Net";
const char* password = "12345678";

// Fixed IP (192.168.4.100 avoids conflicts with phones/laptops)
IPAddress local_IP(192, 168, 4, 100);
IPAddress gateway(192, 168, 4, 1);
IPAddress subnet(255, 255, 255, 0);

WebServer server(80);

const int alertPin = 2;       // Built-in LED or active buzzer
const float threshold = 3.5;  // Sensitivity threshold
float baselineRSSI = 0;
float currentRSSI = 0;
float diff = 0;
bool motionDetected = false;
int alertCount = 0;
unsigned long lastMotionTime = 0;

const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 Wi-Fi Radar</title>
  <style>
    body { font-family: 'Courier New', monospace; text-align: center; background: #0a0f0a; color: #00ff66; margin: 0; padding: 15px; }
    .container { max-width: 420px; margin: 0 auto; background: #101910; padding: 20px; border-radius: 14px; border: 1px solid #1f3d1f; box-shadow: 0 0 20px rgba(0,255,102,0.15); }
    h2 { margin: 0 0 12px; letter-spacing: 2px; font-size: 20px; }
    canvas { background: #050a05; border-radius: 50%; border: 2px solid #00ff66; box-shadow: 0 0 15px rgba(0,255,102,0.3); max-width: 100%; }
    .status { font-size: 18px; font-weight: bold; padding: 10px; border-radius: 6px; margin: 15px 0; letter-spacing: 1px; }
    .safe { background: #0d2b0d; color: #00ff66; border: 1px solid #00ff66; }
    .alert { background: #3b0a0a; color: #ff3b3b; border: 1px solid #ff3b3b; }
    .grid { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; font-size: 14px; margin-bottom: 15px; color: #88cc88; }
    .box { background: #0a120a; padding: 8px; border-radius: 6px; border: 1px solid #1a331a; }
    .val { font-size: 16px; font-weight: bold; color: #fff; display: block; margin-top: 3px; }
    button { background: #00aa44; color: #000; font-weight: bold; border: none; padding: 10px 20px; border-radius: 6px; font-size: 15px; cursor: pointer; width: 100%; }
    button:hover { background: #00ff66; }
  </style>
</head>
<body>
  <div class="container">
    <h2>WI-FI RADAR MONITOR</h2>
    <canvas id="radar" width="280" height="280"></canvas>
    <div id="statusBox" class="status safe">AREA SECURE</div>
    <div class="grid">
      <div class="box">SIGNAL<span id="rssi" class="val">-- dBm</span></div>
      <div class="box">BASELINE<span id="base" class="val">-- dBm</span></div>
      <div class="box">DISTURBANCE<span id="diff" class="val">0.00 dB</span></div>
      <div class="box">ALERTS<span id="count" class="val">0</span></div>
    </div>
    <button onclick="recalibrate()">RECALIBRATE ROOM</button>
  </div>

  <script>
    const canvas = document.getElementById('radar');
    const ctx = canvas.getContext('2d');
    const cx = canvas.width / 2;
    const cy = canvas.height / 2;
    const radius = cx - 8;

    let angle = 0;
    let isMotion = false;
    let currentDiff = 0;
    let blips = [];

    function drawRadar() {
      // Fade previous frame for sweep trail effect
      ctx.fillStyle = 'rgba(5, 10, 5, 0.12)';
      ctx.fillRect(0, 0, canvas.width, canvas.height);

      const mainColor = isMotion ? '#ff3b3b' : '#00ff66';
      canvas.style.borderColor = mainColor;

      // Draw concentric rings
      ctx.strokeStyle = isMotion ? 'rgba(255, 59, 59, 0.3)' : 'rgba(0, 255, 102, 0.25)';
      ctx.lineWidth = 1;
      for (let r = 1; r <= 4; r++) {
        ctx.beginPath();
        ctx.arc(cx, cy, (radius / 4) * r, 0, Math.PI * 2);
        ctx.stroke();
      }

      // Draw crosshairs
      ctx.beginPath();
      ctx.moveTo(cx - radius, cy); ctx.lineTo(cx + radius, cy);
      ctx.moveTo(cx, cy - radius); ctx.lineTo(cx, cy + radius);
      ctx.stroke();

      // Draw rotating sweep line
      const sx = cx + Math.cos(angle) * radius;
      const sy = cy + Math.sin(angle) * radius;
      ctx.strokeStyle = mainColor;
      ctx.lineWidth = 2;
      ctx.beginPath();
      ctx.moveTo(cx, cy);
      ctx.lineTo(sx, sy);
      ctx.stroke();

      // Draw and fade target blips
      for (let i = blips.length - 1; i >= 0; i--) {
        const b = blips[i];
        ctx.fillStyle = `rgba(255, 40, 40, ${b.alpha})`;
        ctx.beginPath();
        ctx.arc(b.x, b.y, b.size, 0, Math.PI * 2);
        ctx.fill();
        b.alpha -= 0.015;
        b.size += 0.15;
        if (b.alpha <= 0) blips.splice(i, 1);
      }

      angle += 0.04;
      if (angle > Math.PI * 2) angle = 0;
      requestAnimationFrame(drawRadar);
    }

    function updateData() {
      fetch('/data').then(r => r.json()).then(d => {
        document.getElementById('rssi').innerText = d.rssi.toFixed(1) + ' dBm';
        document.getElementById('base').innerText = d.base.toFixed(1) + ' dBm';
        document.getElementById('diff').innerText = d.diff.toFixed(2) + ' dB';
        document.getElementById('count').innerText = d.count;

        isMotion = d.motion;
        currentDiff = d.diff;

        const box = document.getElementById('statusBox');
        if (d.motion) {
          box.innerText = 'MOTION DETECTED!';
          box.className = 'status alert';
          // Add a blip along the current sweep angle; stronger disturbance = closer to center
          const distRatio = Math.max(0.2, Math.min(0.85, 1 - (d.diff / 15)));
          const bx = cx + Math.cos(angle) * (radius * distRatio);
          const by = cy + Math.sin(angle) * (radius * distRatio);
          blips.push({ x: bx, y: by, alpha: 1.0, size: 5 });
        } else {
          box.innerText = 'AREA SECURE';
          box.className = 'status safe';
        }
      }).catch(() => {});
    }

    function recalibrate() { fetch('/calibrate'); }

    drawRadar();
    setInterval(updateData, 250);
  </script>
</body>
</html>
)rawliteral";

void calibrateBaseline() {
  long sum = 0;
  for (int i = 0; i < 25; i++) {
    sum += WiFi.RSSI();
    delay(40);
  }
  baselineRSSI = sum / 25.0;
}

void handleRoot() {
  server.send(200, "text/html", index_html);
}

void handleData() {
  String json = "{\"rssi\":" + String(currentRSSI) +
                ",\"base\":" + String(baselineRSSI) +
                ",\"diff\":" + String(diff) +
                ",\"motion\":" + String(motionDetected ? "true" : "false") +
                ",\"count\":" + String(alertCount) + "}";
  server.send(200, "application/json", json);
}

void handleCalibrate() {
  calibrateBaseline();
  alertCount = 0;
  server.send(200, "text/plain", "OK");
}

void setup() {
  Serial.begin(115200);
  pinMode(alertPin, OUTPUT);
  digitalWrite(alertPin, LOW);

  WiFi.config(local_IP, gateway, subnet);
  WiFi.begin(ssid, password);

  Serial.print("Connecting to Transmitter ESP32");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected! Radar Dashboard IP: http://192.168.4.100");

  calibrateBaseline();

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.on("/calibrate", handleCalibrate);
  server.begin();
}

void loop() {
  server.handleClient();

  long sum = 0;
  for (int i = 0; i < 8; i++) {
    sum += WiFi.RSSI();
    delay(10);
  }
  currentRSSI = sum / 8.0;
  diff = abs(currentRSSI - baselineRSSI);

  if (diff > threshold) {
    if (!motionDetected) {
      alertCount++;
    }
    motionDetected = true;
    lastMotionTime = millis();
    digitalWrite(alertPin, HIGH);
  } else {
    if (millis() - lastMotionTime > 2000) {
      motionDetected = false;
      digitalWrite(alertPin, LOW);
      baselineRSSI = (baselineRSSI * 0.95) + (currentRSSI * 0.05);
    }
  }
}