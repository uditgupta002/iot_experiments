#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <DHT.h>

#define DHTPIN 19
#define DHTTYPE DHT11

// WIFI credentials
const char* ssid = "MUHub";
const char* password = "Mansi@@5858";

DHT dht(DHTPIN, DHTTYPE);
AsyncWebServer server(80);

// Threshold model
float TEMP_MIN = 20.0;
float TEMP_MAX = 30.0;
float HUM_MIN  = 30.0;
float HUM_MAX  = 70.0;

float temperature = 0;
float humidity = 0;
String anomalyMessage = "Normal";

unsigned long lastRead = 0;

String htmlPage = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<title>ESP32 Edge AI Monitor</title>
<style>
  body { font-family: Arial, sans-serif; background: #1a1a2e; color: #eee; text-align: center; margin: 0; padding: 20px; }
  h2 { color: #00d4ff; }
  canvas { background: #16213e; border-radius: 10px; border: 1px solid #0f3460; }
  #status { font-size: 18px; margin-top: 15px; padding: 10px; background: #16213e; border-radius: 8px; display: inline-block; }
  .normal { color: #00ff88; }
  .anomaly { color: #ff4444; }
</style>
</head>
<body>
<h2>ESP32 Edge AI Monitor</h2>
<canvas id="chart" width="700" height="350"></canvas>
<p id="status">Loading...</p>

<script>
const canvas = document.getElementById('chart');
const ctx = canvas.getContext('2d');

let history = [];
const MAX = 20;

const PAD_LEFT   = 60;
const PAD_RIGHT  = 20;
const PAD_TOP    = 40;
const PAD_BOTTOM = 50;

function drawChart() {
    const W = canvas.width;
    const H = canvas.height;

    const chartW = W - PAD_LEFT - PAD_RIGHT;
    const chartH = H - PAD_TOP  - PAD_BOTTOM;

    ctx.clearRect(0, 0, W, H);

    // ── Background ──────────────────────────────────────────
    ctx.fillStyle = '#16213e';
    ctx.fillRect(0, 0, W, H);

    if (history.length < 2) {
        ctx.fillStyle = '#aaa';
        ctx.font = '16px Arial';
        ctx.textAlign = 'center';
        ctx.fillText('Waiting for data...', W / 2, H / 2);
        return;
    }

    const temps = history.map(d => d.temp);
    const hums  = history.map(d => d.hum);
    const allV  = [...temps, ...hums];
    const rawMin = Math.min(...allV);
    const rawMax = Math.max(...allV);
    const padding = (rawMax - rawMin) < 10 ? 5 : (rawMax - rawMin) * 0.15;
    const minV  = Math.floor(rawMin - padding);
    const maxV  = Math.ceil (rawMax + padding);
    const range = maxV - minV;

    function toX(i) {
        return PAD_LEFT + i * (chartW / (MAX - 1));
    }
    function toY(v) {
        return PAD_TOP + chartH - ((v - minV) / range) * chartH;
    }

    // ── Gridlines & Y-axis labels ────────────────────────────
    const gridCount = 6;
    ctx.textAlign = 'right';
    ctx.font = '12px Arial';

    for (let i = 0; i <= gridCount; i++) {
        const v = minV + (range / gridCount) * i;
        const y = toY(v);

        // Gridline
        ctx.strokeStyle = '#1e3a5f';
        ctx.lineWidth = 1;
        ctx.setLineDash([4, 4]);
        ctx.beginPath();
        ctx.moveTo(PAD_LEFT, y);
        ctx.lineTo(PAD_LEFT + chartW, y);
        ctx.stroke();
        ctx.setLineDash([]);

        // Y label
        ctx.fillStyle = '#aaa';
        ctx.fillText(v.toFixed(1), PAD_LEFT - 8, y + 4);
    }

    // ── X-axis time labels ───────────────────────────────────
    ctx.textAlign = 'center';
    ctx.font = '11px Arial';
    ctx.fillStyle = '#aaa';

    const step = Math.max(1, Math.floor(history.length / 5));
    history.forEach((d, i) => {
        if (i % step === 0 || i === history.length - 1) {
            const x = toX(i);
            ctx.fillText(d.label, x, PAD_TOP + chartH + 18);

            // Tick
            ctx.strokeStyle = '#aaa';
            ctx.lineWidth = 1;
            ctx.beginPath();
            ctx.moveTo(x, PAD_TOP + chartH);
            ctx.lineTo(x, PAD_TOP + chartH + 5);
            ctx.stroke();
        }
    });

    // ── Axes ─────────────────────────────────────────────────
    ctx.strokeStyle = '#aaa';
    ctx.lineWidth = 1.5;
    ctx.setLineDash([]);
    ctx.beginPath();
    // Y axis
    ctx.moveTo(PAD_LEFT, PAD_TOP);
    ctx.lineTo(PAD_LEFT, PAD_TOP + chartH);
    // X axis
    ctx.lineTo(PAD_LEFT + chartW, PAD_TOP + chartH);
    ctx.stroke();

    // ── Draw line helper ─────────────────────────────────────
    function drawLine(data, color) {
        ctx.strokeStyle = color;
        ctx.lineWidth = 2.5;
        ctx.lineJoin = 'round';
        ctx.beginPath();
        data.forEach((v, i) => {
            const x = toX(i);
            const y = toY(v);
            i === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y);
        });
        ctx.stroke();

        // Dots at each data point
        ctx.fillStyle = color;
        data.forEach((v, i) => {
            ctx.beginPath();
            ctx.arc(toX(i), toY(v), 3.5, 0, Math.PI * 2);
            ctx.fill();
        });
    }

    drawLine(temps, '#ff6b6b');
    drawLine(hums,  '#00d4ff');

    // ── Y-axis title ─────────────────────────────────────────
    ctx.save();
    ctx.translate(15, PAD_TOP + chartH / 2);
    ctx.rotate(-Math.PI / 2);
    ctx.textAlign = 'center';
    ctx.fillStyle = '#aaa';
    ctx.font = '13px Arial';
    ctx.fillText('Value (C / %)', 0, 0);
    ctx.restore();

    // ── X-axis title ─────────────────────────────────────────
    ctx.textAlign = 'center';
    ctx.fillStyle = '#aaa';
    ctx.font = '13px Arial';
    ctx.fillText('Time', PAD_LEFT + chartW / 2, H - 5);

    // ── Legend ───────────────────────────────────────────────
    const lx = PAD_LEFT + chartW - 160;
    const ly = PAD_TOP + 10;

    ctx.fillStyle = '#16213e';
    ctx.strokeStyle = '#0f3460';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.roundRect(lx - 10, ly - 5, 165, 50, 6);
    ctx.fill();
    ctx.stroke();

    // Temp legend
    ctx.strokeStyle = '#ff6b6b';
    ctx.lineWidth = 2.5;
    ctx.beginPath();
    ctx.moveTo(lx, ly + 10); ctx.lineTo(lx + 25, ly + 10);
    ctx.stroke();
    ctx.fillStyle = '#ff6b6b';
    ctx.beginPath(); ctx.arc(lx + 12, ly + 10, 3.5, 0, Math.PI*2); ctx.fill();
    ctx.fillStyle = '#eee';
    ctx.textAlign = 'left';
    ctx.font = '13px Arial';
    ctx.fillText('Temperature(C)', lx + 32, ly + 14);

    // Hum legend
    ctx.strokeStyle = '#00d4ff';
    ctx.lineWidth = 2.5;
    ctx.beginPath();
    ctx.moveTo(lx, ly + 32); ctx.lineTo(lx + 25, ly + 32);
    ctx.stroke();
    ctx.fillStyle = '#00d4ff';
    ctx.beginPath(); ctx.arc(lx + 12, ly + 32, 3.5, 0, Math.PI*2); ctx.fill();
    ctx.fillStyle = '#eee';
    ctx.fillText('Humidity(%)', lx + 32, ly + 36);
}

async function fetchData() {
    try {
        const res  = await fetch('/data');
        const data = await res.json();

        if (history.length >= MAX) history.shift();
        history.push({
            temp:  data.temp,
            hum:   data.hum,
            label: new Date().toLocaleTimeString([], { hour: '2-digit', minute: '2-digit', second: '2-digit' })
        });

        drawChart();

        const isAnomaly = data.status !== 'Normal';
        const statusEl  = document.getElementById('status');
        statusEl.innerHTML =
            'Temp: <b>' + data.temp.toFixed(1) + 'C</b> &nbsp;|&nbsp; ' +
            'Hum: <b>'  + data.hum.toFixed(1)  + '%</b> &nbsp;|&nbsp; ' +
            'Status: <b>'  + data.status + '</b>';
        statusEl.className = isAnomaly ? 'anomaly' : 'normal';

    } catch(e) {
        document.getElementById('status').innerHTML = 'Fetch error: ' + e;
    }
}

setInterval(fetchData, 2000);
fetchData();
</script>
</body>
</html>
)rawliteral";

void setup(){
  Serial.begin(115200);
  dht.begin();

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nConnected!");
  Serial.println(WiFi.localIP());

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/html", htmlPage);
  });

  server.on("/data", HTTP_GET, [](AsyncWebServerRequest *request){
    String json = "{";
    json += "\"temp\":" + String(temperature) + ",";
    json += "\"hum\":" + String(humidity) + ",";
    json += "\"status\":\"" + anomalyMessage + "\"";
    json += "}";
    request->send(200, "application/json", json);
  });

  server.begin();
}

void loop(){
  if(millis() - lastRead > 2000){
    lastRead = millis();

    float t = dht.readTemperature();
    float h = dht.readHumidity();

    if(!isnan(t) && !isnan(h)){
        temperature = t;
        humidity = h;

        if(t < TEMP_MIN || t > TEMP_MAX || 
           h < HUM_MIN  || h > HUM_MAX){
            anomalyMessage = "ANOMALY DETECTED";
            Serial.println("ANOMALY: Value outside threshold window.");
        } else {
            anomalyMessage = "Normal";
        }

        Serial.print("Temp: ");
        Serial.print(t);
        Serial.print(" | Hum: ");
        Serial.println(h);
    }
  }
}