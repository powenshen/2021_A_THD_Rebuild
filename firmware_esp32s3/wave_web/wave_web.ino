#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>

static const char *AP_SSID = "THD-Meter-S3";
static const char *AP_PASS = "12345678";
static const uint32_t MSPM0_UART_BAUD = 38400U;
static const int MSPM0_RX_PIN = 17;
static const int MSPM0_TX_PIN = 18;

WebServer server(80);

static String rxLine;
static String latestJson;
static uint32_t latestMillis;
static bool hasData;
static bool measuring;

static const char INDEX_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>THD Meter</title>
<style>
body{margin:0;font-family:Arial,Helvetica,sans-serif;background:#101418;color:#eef3f6}
.wrap{max-width:760px;margin:0 auto;padding:18px}
.top{display:flex;align-items:center;justify-content:space-between;gap:12px}
h1{font-size:24px;margin:0}
button{font-size:17px;border:0;border-radius:6px;padding:11px 18px;background:#2fb36d;color:#fff}
button:active{transform:translateY(1px)}
.grid{display:grid;grid-template-columns:repeat(3,1fr);gap:10px;margin:18px 0}
.metric{background:#1b2229;border:1px solid #2d3740;border-radius:6px;padding:12px}
.label{font-size:13px;color:#95a3ad}
.value{font-size:23px;margin-top:7px;min-height:28px}
canvas{width:100%;height:220px;background:#0b0f13;border:1px solid #2d3740;border-radius:6px}
.bars{margin-top:14px}
.bar{display:grid;grid-template-columns:42px 1fr 56px;gap:10px;align-items:center;margin:8px 0}
.track{height:14px;background:#25313a;border-radius:4px;overflow:hidden}
.fill{height:100%;background:#4aa3ff;width:0%}
.status{font-size:13px;color:#95a3ad;margin-top:12px;min-height:18px}
@media(max-width:560px){.grid{grid-template-columns:1fr}.value{font-size:21px}}
</style>
</head>
<body>
<div class="wrap">
  <div class="top">
    <h1>THD Meter</h1>
    <button onclick="startMeasure()">Measure</button>
  </div>
  <div class="grid">
    <div class="metric"><div class="label">Fundamental</div><div class="value" id="freq"></div></div>
    <div class="metric"><div class="label">THD</div><div class="value" id="thd"></div></div>
    <div class="metric"><div class="label">Vpp</div><div class="value" id="vpp"></div></div>
  </div>
  <canvas id="wave" width="720" height="220"></canvas>
  <div class="bars" id="bars"></div>
  <div class="status" id="status"></div>
</div>
<script>
let lastSeq = null;
let measuring = false;

function $(id){return document.getElementById(id);}

function setBlank(){
  $('freq').textContent = '';
  $('thd').textContent = '';
  $('vpp').textContent = '';
  drawWave(null);
  drawBars(null);
  $('status').textContent = '';
}

function drawWave(points){
  const c = $('wave');
  const ctx = c.getContext('2d');
  ctx.clearRect(0,0,c.width,c.height);
  ctx.strokeStyle = '#26323b';
  ctx.lineWidth = 1;
  ctx.beginPath();
  ctx.moveTo(0,c.height/2);
  ctx.lineTo(c.width,c.height/2);
  ctx.stroke();
  if(!points || !points.length){return;}
  ctx.strokeStyle = '#47d18c';
  ctx.lineWidth = 2;
  ctx.beginPath();
  points.forEach((v,i)=>{
    const x = i * c.width / (points.length - 1);
    const y = c.height - (v / 255) * c.height;
    if(i === 0){ctx.moveTo(x,y);}else{ctx.lineTo(x,y);}
  });
  ctx.stroke();
}

function drawBars(harm){
  const el = $('bars');
  el.innerHTML = '';
  for(let i=0;i<5;i++){
    const value = harm ? harm[i] : null;
    const ratio = value == null ? '' : (value / 1000).toFixed(3);
    const pct = value == null ? 0 : Math.max(0, Math.min(100, value / 10));
    const row = document.createElement('div');
    row.className = 'bar';
    row.innerHTML = `<div>H${i+1}</div><div class="track"><div class="fill" style="width:${pct}%"></div></div><div>${ratio}</div>`;
    el.appendChild(row);
  }
}

async function startMeasure(){
  setBlank();
  measuring = true;
  $('status').textContent = 'measuring...';
  try {
    await fetch('/start', {cache:'no-store'});
  } catch(e) {
    $('status').textContent = 'start request failed';
  }
}

function render(payload){
  if(payload.error){
    measuring = false;
    lastSeq = payload.seq;
    $('status').textContent = `measurement failed: ${payload.error}`;
    return;
  }
  $('freq').textContent = payload.freq == null ? '' : `${payload.freq} Hz`;
  $('thd').textContent = payload.thd_x100 == null ? '' : `${(payload.thd_x100 / 100).toFixed(2)} %`;
  $('vpp').textContent = payload.vpp == null ? '' : `${payload.vpp} mV`;
  drawWave(payload.wave);
  drawBars(payload.harm);
  measuring = false;
  lastSeq = payload.seq;
  $('status').textContent = `mspm0 uart #${payload.seq}`;
}

async function poll(){
  try {
    const r = await fetch('/data', {cache:'no-store'});
    const data = await r.json();
    if(data.hasData && data.payload){
      if(data.payload.seq !== lastSeq){
        render(data.payload);
      }
    } else if(measuring) {
      $('status').textContent = 'measuring...';
    }
  } catch(e) {
    $('status').textContent = 'connection lost';
  }
}

setBlank();
setInterval(poll, 400);
</script>
</body>
</html>
)HTML";

static bool looksLikeProtocolJson(const String &line)
{
    if (!line.startsWith("{") || !line.endsWith("}")) {
        return false;
    }

    const bool measurement = (line.indexOf("\"seq\"") >= 0) &&
                             (line.indexOf("\"freq\"") >= 0) &&
                             (line.indexOf("\"harm\"") >= 0) &&
                             (line.indexOf("\"wave\"") >= 0);
    const bool error = (line.indexOf("\"seq\"") >= 0) &&
                       (line.indexOf("\"error\"") >= 0);
    return measurement || error;
}

static void pollMspm0()
{
    while (Serial1.available() > 0) {
        const char ch = (char) Serial1.read();
        if (ch == '\n') {
            rxLine.trim();
            if (looksLikeProtocolJson(rxLine)) {
                latestJson = rxLine;
                latestMillis = millis();
                hasData = true;
                measuring = false;
                Serial.print("RX frame: ");
                Serial.println(latestJson);
            } else if (rxLine.length() > 0) {
                Serial.print("Ignored RX line: ");
                Serial.println(rxLine);
            }
            rxLine = "";
        } else if (ch != '\r') {
            if (rxLine.length() < 900) {
                rxLine += ch;
            } else {
                rxLine = "";
            }
        }
    }
}

static void handleRoot()
{
    server.send_P(200, "text/html", INDEX_HTML);
}

static void handleData()
{
    String body = "{\"hasData\":";
    body += (hasData ? "true" : "false");
    body += ",\"measuring\":";
    body += (measuring ? "true" : "false");
    body += ",\"age_ms\":";
    body += (hasData ? String(millis() - latestMillis) : String(0));
    body += ",\"payload\":";
    body += (hasData ? latestJson : String("null"));
    body += "}";
    server.send(200, "application/json", body);
}

static void handleStart()
{
    measuring = true;
    hasData = false;
    latestJson = "";
    Serial1.write('X');
    Serial.println("Start requested, sent X to MSPM0 UART1");
    server.send(200, "application/json", "{\"ok\":true}");
}

void setup()
{
    Serial.begin(115200);
    Serial1.begin(MSPM0_UART_BAUD, SERIAL_8N1, MSPM0_RX_PIN, MSPM0_TX_PIN);

    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);

    server.on("/", handleRoot);
    server.on("/data", handleData);
    server.on("/start", handleStart);
    server.begin();

    Serial.println();
    Serial.println("THD Meter web dashboard started");
    Serial.print("SSID: ");
    Serial.println(AP_SSID);
    Serial.println("URL: http://192.168.4.1");
}

void loop()
{
    pollMspm0();
    server.handleClient();
}
