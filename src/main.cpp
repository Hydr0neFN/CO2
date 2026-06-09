#include <Arduino.h>
#include <Wire.h>
#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include "time.h"
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_BME280.h>
#include <SparkFun_SCD4x_Arduino_Library.h>
#include <Adafruit_NeoPixel.h>

// ----- PINS -----
#define PIN_WIRE0_SDA 19
#define PIN_WIRE0_SCL 18
#define PIN_WIRE1_SDA 17
#define PIN_WIRE1_SCL 16
#define BUTTON_PIN 34
#define BUTTON2_PIN 35
#define NEOPIXEL_PIN 5
#define NEOPIXEL_COUNT 152
#define NEOPIXEL_MAX_MILLIAMPS 5000

// ----- OLED DIMENSIONS -----
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

// ----- HISTORY GRAPH SETTINGS -----
#define GRAPH_WIDTH 128
#define GRAPH_HEIGHT 20
#define GRAPH_Y 44
#define HISTORY_SIZE 128
#define HISTORY_INTERVAL 140625  // ~141s per sample → 5h window

// ----- ESP-NOW -----
// Channel must match the router channel that Radar_Kitchen is on.
// Check your router (common: 1, 6, 11). Adjust if packets don't arrive.
#define ESPNOW_CHANNEL 6

struct __attribute__((packed)) CO2Packet {
  int16_t co2;
  float   temp;
  float   hum;
  uint8_t lightOn;  // 0=off, 1=on (for HomeKit sync)
};

struct __attribute__((packed)) TimePacket {
  uint32_t unixUtc;  // seconds since epoch, UTC
};

struct __attribute__((packed)) LightCommand {
  uint8_t on;  // 0=off, 1=on (sent from Radar_Kitchen on HomeKit change)
};

static uint8_t broadcastAddr[] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static bool    espnowReady     = false;
static unsigned long lastSendTime = 0;
static int     lastSendResult  = -1;  // -1=never sent, 0=ok, 1=fail
static bool          timeSet        = false;
static unsigned long lastTimeRecv   = 0;  // millis() of last time reply from Radar_Kitchen
static int     lastActiveStage = 1;   // last non-zero stage, restored when HomeKit turns on

// Forward declarations needed by onEspNowRecv
extern int lightStage;
static void applyNeoPixelStage(int stage);

void onEspNowRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len == sizeof(TimePacket)) {
    TimePacket pkt;
    memcpy(&pkt, data, sizeof(pkt));
    struct timeval tv = { .tv_sec = pkt.unixUtc, .tv_usec = 0 };
    settimeofday(&tv, nullptr);
    lastTimeRecv = millis();
    if (!timeSet) {
      setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
      tzset();
      timeSet = true;
    }
  } else if (len == sizeof(LightCommand)) {
    LightCommand cmd;
    memcpy(&cmd, data, sizeof(cmd));
    lightStage = cmd.on ? lastActiveStage : 0;
    applyNeoPixelStage(lightStage);
    // Reset send timer so the next timed packet immediately confirms the new state
    lastSendTime = 0;
  }
}

// ----- OBJECTS -----
Adafruit_SSD1306  display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
Adafruit_BME280   bme;
SCD4x             scd4x;
Adafruit_NeoPixel neopixel(NEOPIXEL_COUNT, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);

// ----- VOLATILE VARIABLES (INTERRUPT) -----
volatile bool buttonPressedFlag  = false;
volatile bool button2PressedFlag = false;
volatile unsigned long lastInterruptTime  = 0;
volatile unsigned long lastInterruptTime2 = 0;
const unsigned long debounceDelay = 250;

// ----- STATE VARIABLES -----
bool isScreenOn        = true;
unsigned long bootTime = 0;
bool statusLedDisabled = false;
int lightStage = 0;  // 0=off, 1=high(100%), 2=med(50%), 3=low(15%) — also written by onEspNowRecv

float currentTemp = 0;
float currentHum  = 0;
int   currentCO2  = 0;
bool  firstReadingDone  = false;
unsigned long lastSensorSuccess  = 0;
unsigned long sensorRestartedAt  = 0;
bool          sensorRestarting   = false;

// ----- HISTORY BUFFER -----
int  co2History[HISTORY_SIZE];
int  historyIndex = 0;
int  historyCount = 0;
unsigned long lastHistoryUpdate = 0;

// ----- TIMERS -----
unsigned long lastDisplayUpdate = 0;
int loadBarWidth = 0;

// ----- HELPER: CO2 label -----
String getCO2Status(int co2) {
  if (co2 < 600)  return "Fresh";
  if (co2 < 1000) return "Good";
  if (co2 < 1500) return "Fair";
  if (co2 < 2000) return "Poor";
  return "BAD!";
}

// ----- HELPER: history min/max -----
void getHistoryMinMax(int &minVal, int &maxVal) {
  minVal = 5000; maxVal = 400;
  int count = min(historyCount, HISTORY_SIZE);
  for (int i = 0; i < count; i++) {
    if (co2History[i] < minVal) minVal = co2History[i];
    if (co2History[i] > maxVal) maxVal = co2History[i];
  }
  if (maxVal - minVal < 100) {
    minVal = max(400, minVal - 50);
    maxVal = minVal + 100;
  }
}

// ----- DRAW HISTORY GRAPH -----
void drawGraph() {
  if (historyCount < 2) return;
  int minCO2, maxCO2;
  getHistoryMinMax(minCO2, maxCO2);
  display.drawRect(0, GRAPH_Y, GRAPH_WIDTH, GRAPH_HEIGHT, SSD1306_WHITE);
  int count    = min(historyCount, HISTORY_SIZE);
  int startIdx = (historyIndex - count + HISTORY_SIZE) % HISTORY_SIZE;
  for (int i = 1; i < count; i++) {
    int idx0 = (startIdx + i - 1) % HISTORY_SIZE;
    int idx1 = (startIdx + i)     % HISTORY_SIZE;
    int x0 = map(i - 1, 0, HISTORY_SIZE - 1, 1, GRAPH_WIDTH - 2);
    int x1 = map(i,     0, HISTORY_SIZE - 1, 1, GRAPH_WIDTH - 2);
    int y0 = map(co2History[idx0], minCO2, maxCO2, GRAPH_Y + GRAPH_HEIGHT - 2, GRAPH_Y + 1);
    int y1 = map(co2History[idx1], minCO2, maxCO2, GRAPH_Y + GRAPH_HEIGHT - 2, GRAPH_Y + 1);
    display.drawLine(x0, y0, x1, y1, SSD1306_WHITE);
  }
}

// ----- ISR -----
void IRAM_ATTR handleButtonInterrupt() {
  unsigned long t = millis();
  if (t - lastInterruptTime > debounceDelay) { buttonPressedFlag = true; lastInterruptTime = t; }
}
void IRAM_ATTR handleButton2Interrupt() {
  unsigned long t = millis();
  if (t - lastInterruptTime2 > debounceDelay) { button2PressedFlag = true; lastInterruptTime2 = t; }
}

// ----- NEOPIXEL: color temperature (mireds) → RGB -----
static void colorTempToRGB(int mireds, uint8_t &r, uint8_t &g, uint8_t &b) {
  float kelvin = 1000000.0f / mireds;
  float temp   = kelvin / 100.0f;
  r = (temp <= 66) ? 255 : constrain((int)(329.698727446f * pow(temp - 60, -0.1332047592f)), 0, 255);
  g = (temp <= 66) ? constrain((int)(99.4708025861f * log(temp) - 161.1195681661f), 0, 255)
                   : constrain((int)(288.1221695283f * pow(temp - 60, -0.0755148492f)), 0, 255);
  b = (temp >= 66) ? 255 : (temp <= 19) ? 0
                   : constrain((int)(138.5177312231f * log(temp - 10) - 305.0447927307f), 0, 255);
}

// ----- NEOPIXEL: apply brightness stage (0=off,1=high,2=med,3=low) -----
static void applyNeoPixelStage(int stage) {
  if (stage == 0) { neopixel.clear(); neopixel.show(); return; }
  float brightScale = (stage == 1) ? 1.0f : (stage == 2) ? 0.5f : 0.15f;
  uint8_t r, g, b;
  colorTempToRGB(370, r, g, b);  // ~2700K warm white
  r = (uint8_t)(r * brightScale);
  g = (uint8_t)(g * brightScale);
  b = (uint8_t)(b * brightScale);
  uint32_t totalCurrent = (uint32_t)NEOPIXEL_COUNT * (r + g + b) * 20 / 255;
  if (totalCurrent > NEOPIXEL_MAX_MILLIAMPS) {
    float ps = (float)NEOPIXEL_MAX_MILLIAMPS / totalCurrent;
    r = (uint8_t)(r * ps); g = (uint8_t)(g * ps); b = (uint8_t)(b * ps);
  }
  neopixel.fill(neopixel.Color(r, g, b));
  neopixel.show();
}

// ==================== SETUP ====================
void setup() {
  Serial.begin(115200);
  bootTime = millis();

  for (int i = 0; i < HISTORY_SIZE; i++) co2History[i] = 0;

  // 1. PINS & INTERRUPTS
  pinMode(BUTTON_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), handleButtonInterrupt, FALLING);
  pinMode(BUTTON2_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(BUTTON2_PIN), handleButton2Interrupt, FALLING);

  // 2. I2C & OLED
  Wire.begin(PIN_WIRE0_SDA, PIN_WIRE0_SCL);
  Wire1.begin(PIN_WIRE1_SDA, PIN_WIRE1_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { Serial.println(F("OLED Fail")); for (;;); }
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 24);
  display.println(F("Starting..."));
  display.setCursor(0, 34);
  display.println(F("(ESP-NOW mode)"));
  display.display();

  // 3. SENSORS
  if (!bme.begin(0x76, &Wire)) Serial.println("BME Fail");
  if (!scd4x.begin(Wire1)) Serial.println("SCD Fail");
  scd4x.startPeriodicMeasurement();

  // 4. NEOPIXEL
  neopixel.begin();
  neopixel.setBrightness(255);
  neopixel.clear();
  neopixel.show();

  // 5. ESP-NOW (WiFi radio in STA mode but no AP connection)
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  // Force radio onto the same channel as the router so ESP-NOW peer channel matches
  esp_wifi_set_channel(ESPNOW_CHANNEL, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() == ESP_OK) {
    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, broadcastAddr, 6);
    peer.channel = ESPNOW_CHANNEL;
    peer.encrypt = false;
    peer.ifidx   = WIFI_IF_STA;
    if (esp_now_add_peer(&peer) == ESP_OK) {
      espnowReady = true;
      Serial.printf("ESP-NOW ready on ch%d\n", ESPNOW_CHANNEL);
    } else {
      Serial.println("ESP-NOW add_peer failed");
    }
    esp_now_register_recv_cb(onEspNowRecv);
  } else {
    Serial.println("ESP-NOW init failed");
  }
}

// ==================== LOOP ====================
void loop() {
  if (statusLedDisabled) digitalWrite(2, LOW);

  // --- BUTTON 1: SCREEN TOGGLE ---
  if (buttonPressedFlag) {
    buttonPressedFlag = false;
    if (millis() - bootTime > 5000) {
      isScreenOn = !isScreenOn;
      if (!isScreenOn) { display.clearDisplay(); display.display(); }
    }
  }

  // --- BUTTON 2: LIGHT BRIGHTNESS CYCLE (off → high → med → low → off) ---
  if (button2PressedFlag) {
    button2PressedFlag = false;
    lightStage = (lightStage + 1) % 4;
    if (lightStage > 0) lastActiveStage = lightStage;
    applyNeoPixelStage(lightStage);
    // Immediate send so HomeKit sees the change without waiting for the 3s timer
    if (firstReadingDone && espnowReady) {
      CO2Packet pkt;
      pkt.co2     = (int16_t)currentCO2;
      pkt.temp    = currentTemp;
      pkt.hum     = currentHum;
      pkt.lightOn = (lightStage > 0) ? 1 : 0;
      esp_err_t result = esp_now_send(broadcastAddr, (uint8_t *)&pkt, sizeof(pkt));
      lastSendResult = (result == ESP_OK) ? 0 : 1;
      lastSendTime   = millis();  // reset timer so we don't double-send
    }
  }

  // --- SENSORS ---
  if (scd4x.readMeasurement()) {
    currentCO2  = scd4x.getCO2();
    currentTemp = bme.readTemperature();
    currentHum  = bme.readHumidity();
    firstReadingDone  = true;
    lastSensorSuccess = millis();
    if (!statusLedDisabled) { pinMode(2, OUTPUT); digitalWrite(2, LOW); statusLedDisabled = true; }
  } else if (sensorRestarting && millis() - sensorRestartedAt >= 500) {
    scd4x.startPeriodicMeasurement();
    lastSensorSuccess = millis();
    sensorRestarting  = false;
    Serial.println("SCD4x restarted");
  } else if (firstReadingDone && !sensorRestarting && millis() - lastSensorSuccess > 60000) {
    scd4x.stopPeriodicMeasurement();
    sensorRestartedAt = millis();
    sensorRestarting  = true;
    Serial.println("SCD4x silent, restarting...");
  }

  // --- ESP-NOW SEND (every 3s) ---
  if (firstReadingDone && espnowReady && millis() - lastSendTime > 3000) {
    lastSendTime = millis();
    CO2Packet pkt;
    pkt.co2     = (int16_t)currentCO2;
    pkt.temp    = currentTemp;
    pkt.hum     = currentHum;
    pkt.lightOn = (lightStage > 0) ? 1 : 0;
    esp_err_t result = esp_now_send(broadcastAddr, (uint8_t *)&pkt, sizeof(pkt));
    lastSendResult = (result == ESP_OK) ? 0 : 1;
  }

  // --- UPDATE HISTORY ---
  if (firstReadingDone && millis() - lastHistoryUpdate > HISTORY_INTERVAL
      && millis() - lastSensorSuccess < HISTORY_INTERVAL) {
    lastHistoryUpdate = millis();
    co2History[historyIndex] = currentCO2;
    historyIndex = (historyIndex + 1) % HISTORY_SIZE;
    if (historyCount < HISTORY_SIZE) historyCount++;
  }

  // --- DISPLAY ---
  if (isScreenOn && millis() - lastDisplayUpdate > 500) {
    lastDisplayUpdate = millis();
    display.clearDisplay();

    if (firstReadingDone) {
      // Row 1: big time (synced via ESP-NOW from Radar_Kitchen)
      display.setTextSize(3);
      char timeStr[6];
      struct tm timeinfo;
      if (timeSet && getLocalTime(&timeinfo, 0)) {
        sprintf(timeStr, "%02d:%02d", timeinfo.tm_hour, timeinfo.tm_min);
      } else {
        strcpy(timeStr, "--:--");
      }
      int16_t x1, y1; uint16_t w, h;
      display.getTextBounds(timeStr, 0, 0, &x1, &y1, &w, &h);
      display.setCursor((SCREEN_WIDTH - w) / 2, 0);
      display.print(timeStr);

      display.setTextSize(1);
      display.setCursor(0, 26);
      display.print("CO2:");
      display.print(currentCO2);
      display.print(" ");
      display.print(getCO2Status(currentCO2));

      display.setCursor(0, 36);
      display.print("T:");
      display.print(currentTemp, 1);
      display.print("C  H:");
      display.print((int)currentHum);
      display.print("%");

      // ESP-NOW status — based on last reply received from Radar_Kitchen,
      // not just whether the send succeeded (send has no ACK for broadcasts)
      const char* status;
      if (!espnowReady) {
        status = "NOW ERR";
      } else if (lastTimeRecv == 0) {
        status = "NOW ...";   // never heard back yet
      } else if (millis() - lastTimeRecv < 180000) {
        status = "NOW  OK";   // reply within last 3 min (time is sent every 60s)
      } else {
        status = "NOW DEAD";  // no reply for >3 min — relay likely down
      }
      display.setCursor(SCREEN_WIDTH - (int)strlen(status) * 6, 26);
      display.print(status);

      drawGraph();
    } else {
      display.setTextSize(1);
      display.setCursor(0, 0);
      display.println("CO2 Monitor");
      display.println("ESP-NOW relay mode");
      display.println();
      display.println("Warming up sensors...");
      display.drawRect(10, 54, 108, 8, SSD1306_WHITE);
      display.fillRect(12, 56, loadBarWidth, 4, SSD1306_WHITE);
      loadBarWidth += 2;
      if (loadBarWidth > 104) loadBarWidth = 0;
    }

    display.display();
  }
}
