
#include <Wire.h>
#include <Adafruit_INA219.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <OneWire.h>
#include <DallasTemperature.h>

// DS18B20: DATA -> D7, VCC -> 3.3V, GND -> GND; 4.7k resistor DATA-to-3.3V

// ---------------- PIN CONFIGURATION ----------------

#define SDA_PIN D2
#define SCL_PIN D1

#define WARNING_LED D5
#define FAULT_LED   D6
#define TEMP_PIN    D7

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

// ---------------- OBJECTS ----------------

Adafruit_INA219 ina219;
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

ESP8266WebServer server(80);

OneWire oneWire(TEMP_PIN);
DallasTemperature tempSensor(&oneWire);

// ---------------- WIFI ACCESS POINT ----------------

const char* AP_SSID = "BATTERY_BMS";
const char* AP_PASSWORD = "battery123";

// ---------------- BATTERY CONFIGURATION ----------------

const float BATTERY_CAPACITY_AH = 2.0;

// Provisional display value only.
// Actual SoH needs a measured capacity test.
const float SOH_ESTIMATE_PERCENT = 95.0;

// Configurable software alert threshold.
// Verify against the cell and circuit ratings.
const float OVERCURRENT_LIMIT_MA = 500.0;

// DS18B20 software alert thresholds (verify for your cell and test setup)
const float TEMP_WARNING_C = 45.0;
const float TEMP_FAULT_C = 50.0;

// ---------------- SENSOR VARIABLES ----------------

float voltage = 0.0;
float current = 0.0;
float power = 0.0;
float temperature = 0.0;

float soc = 0.0;
float soh = SOH_ESTIMATE_PERCENT;

bool sensorOK = false;
bool tempOK = false;
bool oledOK = false;

String batteryStatus = "INITIALIZING";
String faultMessage = "Checking battery parameters";

// ---------------- TIMING ----------------

unsigned long previousMillis = 0;
const unsigned long SAMPLE_INTERVAL = 2000;

// ====================================================
//                    SOC ESTIMATION
// ====================================================

float voltageTable[] = {
  3.00, 3.30, 3.50, 3.60, 3.70,
  3.75, 3.80, 3.90, 4.00, 4.10, 4.20
};

float socTable[] = {
  0, 5, 15, 25, 40,
  50, 60, 75, 85, 95, 100
};

float calculateSOC(float batteryVoltage) {

  if (batteryVoltage <= voltageTable[0]) {
    return 0;
  }

  if (batteryVoltage >= voltageTable[10]) {
    return 100;
  }

  for (int i = 0; i < 10; i++) {

    if (batteryVoltage >= voltageTable[i] &&
        batteryVoltage <= voltageTable[i + 1]) {

      float percentage =
        (batteryVoltage - voltageTable[i]) /
        (voltageTable[i + 1] - voltageTable[i]);

      return socTable[i] +
        percentage * (socTable[i + 1] - socTable[i]);
    }
  }

  return 0;
}

// ====================================================
//                  FAULT DETECTION
// ====================================================

void updateBatteryStatus() {

  if (!sensorOK) {

    batteryStatus = "FAULT";
    faultMessage = "INA219 SENSOR ERROR";
  }

  else if (!tempOK) {

    batteryStatus = "FAULT";
    faultMessage = "DS18B20 SENSOR ERROR";
  }

  else if (temperature >= TEMP_FAULT_C) {

    batteryStatus = "FAULT";
    faultMessage = "HIGH TEMPERATURE DETECTED";
  }

  else if (voltage > 4.20) {

    batteryStatus = "FAULT";
    faultMessage = "OVERVOLTAGE DETECTED";
  }

  else if (voltage < 3.00) {

    batteryStatus = "FAULT";
    faultMessage = "CRITICAL LOW VOLTAGE";
  }

  else if (current > OVERCURRENT_LIMIT_MA) {

    batteryStatus = "FAULT";
    faultMessage = "OVERCURRENT DETECTED";
  }

  else if (voltage < 3.30) {

    batteryStatus = "WARNING";
    faultMessage = "LOW BATTERY VOLTAGE";
  }

  else if (temperature >= TEMP_WARNING_C) {

    batteryStatus = "WARNING";
    faultMessage = "HIGH TEMPERATURE WARNING";
  }

  else {

    batteryStatus = "NORMAL";
    faultMessage = "BATTERY OPERATING NORMALLY";
  }
}

// ====================================================
//                    LED CONTROL
// ====================================================

void updateLEDs() {

  // Turn OFF both LEDs first
  digitalWrite(WARNING_LED, LOW);
  digitalWrite(FAULT_LED, LOW);

  if (batteryStatus == "WARNING") {

    digitalWrite(WARNING_LED, HIGH);
  }

  else if (batteryStatus == "FAULT") {

    digitalWrite(FAULT_LED, HIGH);
  }

  // NORMAL: both LEDs remain OFF
}

// ====================================================
//                  SENSOR READING
// ====================================================

void readBatteryParameters() {

  // Read DS18B20 temperature independently
  tempSensor.requestTemperatures();
  float tempReading = tempSensor.getTempCByIndex(0);

  if (tempReading != DEVICE_DISCONNECTED_C &&
      tempReading >= -55.0 && tempReading <= 125.0) {
    temperature = tempReading;
    tempOK = true;
  }
  else {
    tempOK = false;
  }

  if (!sensorOK) {

    voltage = 0;
    current = 0;
    power = 0;
    soc = 0;

    updateBatteryStatus();
    return;
  }

  float busVoltage = ina219.getBusVoltage_V();

  float shuntVoltage =
    ina219.getShuntVoltage_mV() / 1000.0;

  voltage = busVoltage + shuntVoltage;

  current = ina219.getCurrent_mA();

  if (current < 0) {
    current = 0;
  }

  power = voltage * current;

  soc = calculateSOC(voltage);

  updateBatteryStatus();
}

// ====================================================
//                     OLED DISPLAY
// ====================================================

void updateOLED() {

  if (!oledOK) {
    return;
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 0);
  display.println("SMART BATTERY BMS");
  display.drawLine(0, 10, 127, 10, SSD1306_WHITE);

  if (!sensorOK) {
    display.setCursor(0, 20);
    display.println("INA219 SENSOR ERROR");
  } else {
    display.setCursor(0, 12);
    display.print("V:");
    display.print(voltage, 2);
    display.print("V  I:");
    display.print(current, 0);
    display.println("mA");

    display.setCursor(0, 22);
    display.print("Temp:");
    if (tempOK) {
      display.print(temperature, 1);
      display.println(" C");
    } else {
      display.println("SENSOR ERROR");
    }

    display.setCursor(0, 32);
    display.print("Power:");
    display.print(power, 1);
    display.println("mW");

    display.setCursor(0, 42);
    display.print("SoC:");
    display.print(soc, 0);
    display.print("% SoH:");
    display.print(soh, 0);
    display.println("%");
  }

  display.setCursor(0, 54);
  display.print("Status:");
  display.print(batteryStatus);

  display.display();
}

// ====================================================
//                    WEB DASHBOARD
// ====================================================

const char MAIN_page[] PROGMEM = R"rawliteral(

<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">

<title>Smart Battery Management System</title>

<style>

* {
  box-sizing: border-box;
}

body {
  margin: 0;
  padding: 15px;
  font-family: Arial, sans-serif;
  background: linear-gradient(135deg,#101b35,#243b64);
  color: white;
}

header {
  text-align: center;
  padding: 15px 5px;
}

header h1 {
  font-size: 25px;
  margin-bottom: 7px;
}

header p {
  color: #cbd5e1;
  font-size: 13px;
}

.container {
  max-width: 950px;
  margin: auto;
}

.cards {
  display: grid;
  grid-template-columns: repeat(auto-fit,minmax(140px,1fr));
  gap: 13px;
  margin: 20px 0;
}

.card {
  background: #ffffff;
  color: #172554;
  border-radius: 15px;
  padding: 18px 10px;
  text-align: center;
  box-shadow: 0 5px 15px rgba(0,0,0,0.2);
}

.card h3 {
  margin: 0 0 12px;
  font-size: 14px;
  color: #475569;
}

.value {
  font-size: 23px;
  font-weight: bold;
  overflow-wrap: anywhere;
}

.unit {
  font-size: 12px;
  color: #64748b;
  margin-top: 5px;
}

.status-panel {
  margin: 22px 0;
  padding: 22px;
  border-radius: 18px;
  background: white;
  color: #1e293b;
  border-top: 7px solid #16a34a;
  box-shadow: 0 8px 25px rgba(0,0,0,0.25);
  transition: 0.3s;
}

.status-panel.normal {
  border-top-color: #16a34a;
  background: linear-gradient(135deg,#f0fdf4,#ffffff);
}

.status-panel.warning {
  border-top-color: #f59e0b;
  background: linear-gradient(135deg,#fffbeb,#ffffff);
}

.status-panel.fault {
  border-top-color: #dc2626;
  background: linear-gradient(135deg,#fef2f2,#ffffff);
}

.status-heading {
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 12px;
  flex-wrap: wrap;
}

.status-heading h2 {
  font-size: 23px;
  margin: 8px 0;
}

.status-indicator {
  width: 17px;
  height: 17px;
  border-radius: 50%;
  background: #16a34a;
}

.normal .status-indicator {
  background: #16a34a;
  box-shadow: 0 0 12px #16a34a;
}

.warning .status-indicator {
  background: #f59e0b;
  box-shadow: 0 0 12px #f59e0b;
}

.fault .status-indicator {
  background: #dc2626;
  box-shadow: 0 0 12px #dc2626;
  animation: blink 1s infinite;
}

@keyframes blink {
  50% { opacity: 0.25; }
}

.status-message {
  text-align: center;
  font-size: 17px;
  font-weight: bold;
  margin: 15px 0;
}

.status-details {
  display: grid;
  grid-template-columns: repeat(3,1fr);
  gap: 10px;
  margin: 20px 0;
}

.status-details div {
  background: #e2e8f0;
  padding: 13px 5px;
  border-radius: 10px;
  text-align: center;
}

.status-details span {
  display: block;
  font-size: 12px;
  color: #475569;
}

.status-details strong {
  display: block;
  margin-top: 7px;
  font-size: 16px;
}

.alert-title {
  font-weight: bold;
  font-size: 13px;
  margin: 15px 0 8px;
  color: #475569;
}

#alertBox {
  padding: 13px;
  border-radius: 10px;
  background: #dcfce7;
  color: #166534;
  font-weight: bold;
  font-size: 14px;
  text-align: center;
}

.warning #alertBox {
  background: #fef3c7;
  color: #92400e;
}

.fault #alertBox {
  background: #fee2e2;
  color: #991b1b;
}

.graph-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit,minmax(260px,1fr));
  gap: 15px;
  margin-top: 20px;
}

.graph-card {
  background: white;
  color: #172554;
  padding: 15px;
  border-radius: 15px;
  box-shadow: 0 5px 15px rgba(0,0,0,0.2);
}

.graph-card h3 {
  text-align: center;
  margin: 5px 0 12px;
  font-size: 16px;
}

.graph-container {
  width: 100%;
  height: 190px;
}

canvas {
  width: 100%;
  height: 100%;
}

footer {
  text-align: center;
  margin: 25px 0 10px;
  color: #cbd5e1;
  font-size: 12px;
}

@media(max-width:480px) {
  .status-details {
    grid-template-columns: 1fr;
  }

  header h1 {
    font-size: 21px;
  }

  .status-heading h2 {
    font-size: 19px;
  }
}

</style>
</head>

<body>

<header>
  <h1>🔋 SMART BATTERY MANAGEMENT SYSTEM</h1>
  <p>Real-Time Battery Monitoring and Fault Detection</p>
</header>

<div class="container">

  <div class="cards">

    <div class="card">
      <h3>Battery Voltage</h3>
      <div class="value" id="voltage">--</div>
      <div class="unit">Volts (V)</div>
    </div>

    <div class="card">
      <h3>Load Current</h3>
      <div class="value" id="current">--</div>
      <div class="unit">mA</div>
    </div>

    <div class="card">
      <h3>Power</h3>
      <div class="value" id="power">--</div>
      <div class="unit">mW</div>
    </div>

    <div class="card">
      <h3>State of Charge</h3>
      <div class="value" id="soc">--</div>
      <div class="unit">Percentage (%)</div>
    </div>

    <div class="card">
      <h3>State of Health</h3>
      <div class="value" id="soh">--</div>
      <div class="unit">Provisional (%)</div>
    </div>

    <div class="card">
      <h3>Battery Temperature</h3>
      <div class="value" id="temperature">--</div>
      <div class="unit">Degrees Celsius (°C)</div>
    </div>

  </div>

  <div class="status-panel" id="statusPanel">

    <div class="status-heading">
      <span class="status-indicator"></span>
      <h2 id="statusTitle">SYSTEM INITIALIZING</h2>
    </div>

    <div class="status-message" id="faultMessage">
      Checking battery parameters...
    </div>

    <div class="status-details">

      <div>
        <span>Voltage</span>
        <strong id="statusVoltage">-- V</strong>
      </div>

      <div>
        <span>Current</span>
        <strong id="statusCurrent">-- mA</strong>
      </div>

      <div>
        <span>Battery SoC</span>
        <strong id="statusSOC">-- %</strong>
      </div>

    </div>

    <div class="alert-title">CURRENT SYSTEM CONDITION</div>

    <div id="alertBox">Checking system...</div>

  </div>

  <div class="graph-grid">

    <div class="graph-card">
      <h3>Voltage (V)</h3>
      <div class="graph-container">
        <canvas id="voltageGraph"></canvas>
      </div>
    </div>

    <div class="graph-card">
      <h3>Current (mA)</h3>
      <div class="graph-container">
        <canvas id="currentGraph"></canvas>
      </div>
    </div>

    <div class="graph-card">
      <h3>Power (mW)</h3>
      <div class="graph-container">
        <canvas id="powerGraph"></canvas>
      </div>
    </div>

    <div class="graph-card">
      <h3>State of Charge (%)</h3>
      <div class="graph-container">
        <canvas id="socGraph"></canvas>
      </div>
    </div>

  </div>

</div>

<footer>
  ESP8266 Based IoT Smart Battery Monitoring System
  <br>
  Live sensor updates every 2 seconds
</footer>

<script>

let voltageData = [];
let currentData = [];
let powerData = [];
let socData = [];

function addReading(array, value) {

  array.push(value);

  if (array.length > 30) {
    array.shift();
  }
}

function drawGraph(canvasId, values, lineColor, unit) {

  const canvas = document.getElementById(canvasId);
  const ctx = canvas.getContext("2d");

  const rect = canvas.getBoundingClientRect();
  const dpr = window.devicePixelRatio || 1;

  canvas.width = rect.width * dpr;
  canvas.height = rect.height * dpr;

  ctx.setTransform(dpr,0,0,dpr,0,0);

  const width = rect.width;
  const height = rect.height;

  ctx.clearRect(0,0,width,height);

  const left = 42;
  const right = 10;
  const top = 15;
  const bottom = 25;

  const graphWidth = width-left-right;
  const graphHeight = height-top-bottom;

  if (values.length === 0) return;

  let minValue = Math.min(...values);
  let maxValue = Math.max(...values);

  if (minValue === maxValue) {
    maxValue += 1;
    minValue -= 1;
  }

  const padding = (maxValue-minValue)*0.15;

  minValue = Math.max(0,minValue-padding);
  maxValue += padding;

  ctx.strokeStyle = "#e2e8f0";
  ctx.lineWidth = 1;

  for (let i=0;i<=4;i++) {

    let y = top + (graphHeight/4)*i;

    ctx.beginPath();
    ctx.moveTo(left,y);
    ctx.lineTo(width-right,y);
    ctx.stroke();

    let label = (
      maxValue-(maxValue-minValue)*i/4
    ).toFixed(1);

    ctx.fillStyle = "#64748b";
    ctx.font = "10px Arial";
    ctx.textAlign = "right";

    ctx.fillText(label,left-5,y+3);
  }

  ctx.beginPath();
  ctx.strokeStyle = lineColor;
  ctx.lineWidth = 2.5;

  values.forEach((value,index) => {

    let x = left +
      (values.length === 1 ? 0 :
      index/(values.length-1)*graphWidth);

    let y = top +
      (maxValue-value)/(maxValue-minValue)*graphHeight;

    if (index === 0) {
      ctx.moveTo(x,y);
    }
    else {
      ctx.lineTo(x,y);
    }
  });

  ctx.stroke();

  const lastValue = values[values.length-1];

  ctx.fillStyle = lineColor;
  ctx.font = "bold 11px Arial";
  ctx.textAlign = "left";

  ctx.fillText(
    lastValue.toFixed(2)+" "+unit,
    left,
    height-5
  );
}

function updateGraphs() {

  drawGraph("voltageGraph",voltageData,"#2563eb","V");
  drawGraph("currentGraph",currentData,"#16a34a","mA");
  drawGraph("powerGraph",powerData,"#ea580c","mW");
  drawGraph("socGraph",socData,"#9333ea","%");
}

async function updateData() {

  try {

    const response = await fetch("/data");

    if (!response.ok) {
      throw new Error("HTTP error");
    }

    const data = await response.json();

    if (data.sensor) {

      document.getElementById("voltage").innerText =
        Number(data.voltage).toFixed(3);

      document.getElementById("current").innerText =
        Number(data.current).toFixed(2);

      document.getElementById("power").innerText =
        Number(data.power).toFixed(2);

      document.getElementById("soc").innerText =
        Number(data.soc).toFixed(1);

      document.getElementById("soh").innerText =
        Number(data.soh).toFixed(1);

      document.getElementById("temperature").innerText =
        data.tempOK ? Number(data.temperature).toFixed(1) : "Sensor Error";

      addReading(voltageData,Number(data.voltage));
      addReading(currentData,Number(data.current));
      addReading(powerData,Number(data.power));
      addReading(socData,Number(data.soc));

      updateGraphs();

    }
    else {

      document.getElementById("voltage").innerText = "--";
      document.getElementById("current").innerText = "--";
      document.getElementById("power").innerText = "--";
      document.getElementById("soc").innerText = "--";
      document.getElementById("soh").innerText = "--";
      document.getElementById("temperature").innerText =
        data.tempOK ? Number(data.temperature).toFixed(1) : "Sensor Error";
    }

    const panel = document.getElementById("statusPanel");

    panel.classList.remove("normal","warning","fault");

    const status = String(data.status).toUpperCase();

    if (status === "NORMAL") {

      panel.classList.add("normal");

      document.getElementById("statusTitle").innerText =
        "SYSTEM NORMAL";
    }

    else if (status === "WARNING") {

      panel.classList.add("warning");

      document.getElementById("statusTitle").innerText =
        "SYSTEM WARNING";
    }

    else {

      panel.classList.add("fault");

      document.getElementById("statusTitle").innerText =
        "SYSTEM FAULT";
    }

    document.getElementById("faultMessage").innerText =
      data.fault;

    document.getElementById("statusVoltage").innerText =
      data.sensor ? Number(data.voltage).toFixed(3)+" V" : "--";

    document.getElementById("statusCurrent").innerText =
      data.sensor ? Number(data.current).toFixed(2)+" mA" : "--";

    document.getElementById("statusSOC").innerText =
      data.sensor ? Number(data.soc).toFixed(1)+" %" : "--";

    document.getElementById("alertBox").innerText =
      status === "NORMAL"
      ? "No active faults detected"
      : "ALERT: " + data.fault;

  }

  catch(error) {

    document.getElementById("temperature").innerText = "--";

    document.getElementById("statusTitle").innerText =
      "CONNECTION ERROR";

    document.getElementById("faultMessage").innerText =
      "Unable to receive data from ESP8266";

    document.getElementById("alertBox").innerText =
      "Check Wi-Fi connection and refresh the page";

    const panel = document.getElementById("statusPanel");

    panel.classList.remove("normal","warning");
    panel.classList.add("fault");
  }
}

updateData();

setInterval(updateData,2000);

window.addEventListener("resize",updateGraphs);

</script>

</body>
</html>

)rawliteral";

// ====================================================
//                    WEB HANDLERS
// ====================================================

void handleRoot() {

  server.send_P(
    200,
    "text/html",
    MAIN_page
  );
}

void handleData() {

  String json = "{";

  json += "\"voltage\":" + String(voltage,3) + ",";
  json += "\"current\":" + String(current,2) + ",";
  json += "\"power\":" + String(power,2) + ",";
  json += "\"soc\":" + String(soc,1) + ",";
  json += "\"soh\":" + String(soh,1) + ",";
  json += "\"temperature\":" + String(temperature,2) + ",";
  json += "\"tempOK\":";
  json += tempOK ? "true," : "false,";

  json += "\"status\":\"" + batteryStatus + "\",";
  json += "\"fault\":\"" + faultMessage + "\",";

  json += "\"sensor\":";
  json += sensorOK ? "true" : "false";

  json += "}";

  server.send(200,"application/json",json);
}

// ====================================================
//                        SETUP
// ====================================================

void setup() {

  Serial.begin(115200);

  // LED initialization

  pinMode(WARNING_LED,OUTPUT);
  pinMode(FAULT_LED,OUTPUT);

  digitalWrite(WARNING_LED,LOW);
  digitalWrite(FAULT_LED,LOW);

  delay(500);

  Serial.println();
  Serial.println("SMART BATTERY MANAGEMENT SYSTEM");
  Serial.println("--------------------------------");

  // I2C initialization

  Wire.begin(SDA_PIN,SCL_PIN);

  // OLED initialization

  oledOK = display.begin(
    SSD1306_SWITCHCAPVCC,
    0x3C
  );

  if (oledOK) {

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);

    display.setCursor(0,10);
    display.println("SMART BATTERY BMS");

    display.setCursor(0,30);
    display.println("Initializing...");

    display.display();
  }

  // INA219 initialization

  sensorOK = ina219.begin();

  if (sensorOK) {

    ina219.setCalibration_32V_2A();

    Serial.println("INA219 detected");
  }
  else {

    Serial.println("INA219 NOT DETECTED");
  }

  // DS18B20 temperature sensor initialization

  tempSensor.begin();
  tempOK = (tempSensor.getDeviceCount() > 0);

  if (tempOK) {
    Serial.println("DS18B20 detected");
  }
  else {
    Serial.println("DS18B20 NOT DETECTED");
  }

  // Wi-Fi Access Point

  WiFi.mode(WIFI_AP);

  WiFi.softAP(
    AP_SSID,
    AP_PASSWORD
  );

  IPAddress IP = WiFi.softAPIP();

  Serial.println();
  Serial.println("Wi-Fi Access Point Started");

  Serial.print("SSID: ");
  Serial.println(AP_SSID);

  Serial.print("Password: ");
  Serial.println(AP_PASSWORD);

  Serial.print("Dashboard IP: ");
  Serial.println(IP);

  // Web server

  server.on("/",handleRoot);
  server.on("/data",handleData);

  server.begin();

  Serial.println("Web server started");

  // Initial reading

  readBatteryParameters();
  updateLEDs();
  updateOLED();
}

// ====================================================
//                         LOOP
// ====================================================

void loop() {

  server.handleClient();

  unsigned long currentMillis = millis();

  if (currentMillis - previousMillis >= SAMPLE_INTERVAL) {

    previousMillis = currentMillis;

    readBatteryParameters();

    // Update LED according to battery status
    updateLEDs();

    updateOLED();

    Serial.println();
    Serial.println("----- BATTERY PARAMETERS -----");

    if (sensorOK) {

      Serial.print("Voltage: ");
      Serial.print(voltage,3);
      Serial.println(" V");

      Serial.print("Current: ");
      Serial.print(current,2);
      Serial.println(" mA");

      Serial.print("Power: ");
      Serial.print(power,2);
      Serial.println(" mW");

      Serial.print("SoC: ");
      Serial.print(soc,1);
      Serial.println(" %");

      Serial.print("SoH: ");
      Serial.print(soh,1);
      Serial.println(" %");
    }
    else {

      Serial.println("Sensor unavailable");
    }

    if (tempOK) {
      Serial.print("Temperature: ");
      Serial.print(temperature, 2);
      Serial.println(" C");
    }
    else {
      Serial.println("Temperature sensor unavailable");
    }

    Serial.print("Status: ");
    Serial.println(batteryStatus);

    Serial.print("Alert: ");
    Serial.println(faultMessage);

    Serial.println("------------------------------");
  }
}
