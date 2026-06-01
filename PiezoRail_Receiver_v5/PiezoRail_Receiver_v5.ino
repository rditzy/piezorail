// ================================================================
//  PiezoRail — Receiver Firmware v5.0
//  Target : Goutech ESP32-S3 N16R8 (16MB Flash, 8MB OPI PSRAM)
//
//  CHANGES FROM v4.1
//  - SensorPayload struct  : 29 bytes, matches TX v2 (raw int16)
//  - Receiver-side decode  : int16 → engineering units (g, °/s, °C)
//  - Receiver-side anomaly : vibration, shock, thermal, vcap-low
//  - HTTPS POST forward    : piezorail.online (JSON telemetry, async FreeRTOS task)
//  - MQTT publish          : piezorail.online (PubSubClient, optional)
//  - Telemetry JSON        : serialized ONCE per packet, reused for WS+MQTT+cloud
//  - ArduinoJson v7        : JsonDocument (no DynamicJsonDocument)
//  - WiFi AP+STA dual mode : local dashboard + internet MQTT
//  - Dashboard v5          : 4 tabbed sensor charts
//  - /channel endpoint     : reports current WiFi channel for TX alignment
//
//  PIN ASSIGNMENTS (unchanged from v4.1)
//  GPIO8  → OLED SDA      GPIO9  → OLED SCL
//  GPIO4  → Amber RX LED  GPIO6  → Active buzzer
//  GPIO10 → SD CS         GPIO11 → SD MOSI
//  GPIO12 → SD SCK        GPIO13 → SD MISO
//
//  ARDUINO IDE — BOARD SETTINGS (same as v4.1)
//  Board            : ESP32S3 Dev Module
//  Flash Size       : 16MB (128Mb)
//  Flash Mode       : QIO 80MHz
//  PSRAM            : OPI PSRAM
//  Partition Scheme : 16M Flash (3MB APP / 9.9MB FATFS)
//  CPU Freq         : 240MHz
//  USB CDC on Boot  : Enabled (native USB) / Disabled (CH340)
//
//  LIBRARIES
//  1. Adafruit SSD1306     v2.5.7+
//  2. Adafruit GFX         v1.11.9+
//  3. ESPAsyncWebServer    v1.2.3+   (me-no-dev)
//  4. AsyncTCP             v1.1.1+   (me-no-dev)
//  5. ArduinoJson          v7.0.0+
//  6. PubSubClient         v2.8.0+   (knolleary — install via Library Manager)
//
//  MQTT SETUP
//  1. Fill STA_SSID / STA_PASS with your router credentials
//  2. piezorail.online must run a public MQTT broker on port 1883
//  3. Set MQTT_USER / MQTT_PASS if the broker requires authentication
//  4. After boot, open http://192.168.4.1/channel to see the operating
//     channel. Set peer.channel in transmitter code to match.
//
//  CHANNEL NOTE (AP+STA mode)
//  When STA connects to a router, the ESP32 AP is forced to the same
//  channel as the router. ESP-NOW also uses this channel.
//  Transmitter's peer.channel must match. Use /channel endpoint to check.
// ================================================================

#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <math.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "dashboard_v5.h"

// ── WiFi / MQTT credentials ───────────────────────────────────────
#define AP_SSID          "PiezoRail-v5"
#define AP_PASS          "piezorail2026"
#define STA_SSID         "YourWiFiSSID"        // Leave blank to skip STA/MQTT
#define STA_PASS         "YourWiFiPass"

#define MQTT_BROKER      "piezorail.online"
#define MQTT_PORT        1883
#define MQTT_USER        ""                    // Fill if broker requires auth
#define MQTT_PASS_STR    ""
#define MQTT_CLIENT_ID   "piezorail-rx-001"
#define MQTT_TOPIC_BASE  "piezorail/node"

// ── Cloud HTTPS (STA required) ────────────────────────────────────
#define CLOUD_ENABLE     true
#define CLOUD_HOST       "piezorail.online"
#define CLOUD_PORT       8443
#define CLOUD_PATH       "/api/sensor-data.php"  // JSON POST endpoint (see server/api/sensor-data.php)
#define CLOUD_USER       "YOUR_API_USER"   // set before deploy
#define CLOUD_PASS       "YOUR_API_PASS"   // set before deploy
#define CLOUD_INSECURE   true   // Dev: skip TLS verify; prod: false + USE_CLOUD_CA

// Production TLS: copy cloud_ca.h.example → cloud_ca.h, then uncomment both lines:
// #define USE_CLOUD_CA
// #include "cloud_ca.h"

// ── Pins ─────────────────────────────────────────────────────────
#define PIN_SDA          8
#define PIN_SCL          9
#define PIN_LED_RX       4
#define PIN_BUZZER       6
#define PIN_SD_CS        10
#define PIN_SD_MOSI      11
#define PIN_SD_SCK       12
#define PIN_SD_MISO      13

// ── Anomaly thresholds (receiver-side detection) ──────────────────
#define THR_VIBRATION    0.50f   // g   — MPU6050 lateral sqrt(ax²+ay²)
#define THR_SHOCK        2.50f   // g   — ADXL345 total |a|
#define THR_TEMP         75.0f   // °C  — DS18B20
#define THR_VCAP_LOW     2.20f   // V   — supercap depleted

#define ANOM_VIBRATION   0x01
#define ANOM_SHOCK       0x02
#define ANOM_TEMP        0x04
#define ANOM_VCAP        0x08

// ── Raw payload from transmitter (29 bytes, must match TX exactly) ─
typedef struct __attribute__((packed)) {
  uint16_t node_id;
  uint32_t boot_count;
  int16_t  ax_mpu,  ay_mpu,  az_mpu;    // ÷16384 = g  (±2g)
  int16_t  gx_mpu,  gy_mpu,  gz_mpu;    // ÷131   = °/s (±250°/s)
  int16_t  ax_adxl, ay_adxl, az_adxl;   // ×3.9mg  = g  (full-res ±16g)
  int16_t  temp_raw;                     // ×0.0625 = °C
  uint16_t vcap_mv;                      // ÷1000   = V
  uint8_t  status;   // bit0=MPU6050 bit1=ADXL345 bit2=DS18B20
} SensorPayload;     // Total: 29 bytes

// ── Decoded engineering units ─────────────────────────────────────
struct SensorData {
  uint16_t node_id;
  uint32_t boot_count;
  float ax_mpu,  ay_mpu,  az_mpu;   // g
  float gx_mpu,  gy_mpu,  gz_mpu;   // °/s
  float ax_adxl, ay_adxl, az_adxl;  // g
  float temp;    // °C, -99 = disconnected
  float vcap;    // V
  float amp_mpu; // sqrt(ax²+ay²) lateral magnitude
  float amp_adxl;// sqrt(ax²+ay²+az²) total magnitude
  uint8_t status;
  uint8_t anom;
};

// ── History ring buffer ───────────────────────────────────────────
struct HistPt {
  float temp, vcap;
  float ax_mpu,  ay_mpu,  az_mpu;
  float gx_mpu,  gy_mpu,  gz_mpu;
  float ax_adxl, ay_adxl, az_adxl;
  uint32_t t;
};  // 11 floats + uint32 = 48 bytes/pt — 3600pts × 48 = 172KB (PSRAM only)

#define HISTORY_DEFAULT  60
#define HISTORY_PSRAM    3600

HistPt  *history  = nullptr;
int      histMax  = HISTORY_DEFAULT;
int      histIdx  = 0;
int      histFill = 0;

// ── Globals ───────────────────────────────────────────────────────
Adafruit_SSD1306 display(128, 64, &Wire, -1);
AsyncWebServer   server(80);
AsyncWebSocket   ws("/ws");
WiFiClient       mqttNet;
PubSubClient     mqtt(mqttNet);

SensorData latest;
uint32_t   packetCount  = 0;
uint32_t   packetLost   = 0;
int        lastRSSI     = 0;
uint32_t   lastRxMs     = 0;
uint32_t   lastTxTs     = 0;
bool       hasData      = false;
bool       buzzerActive = false;
uint32_t   buzzerUntil  = 0;
uint32_t   ledOffAt     = 0;
uint8_t    oledPage     = 0;
uint32_t   lastRotate   = 0;
bool       mqttOk       = false;
bool       cloudOk      = false;
uint32_t   cloudPosts   = 0;
uint32_t   cloudFails   = 0;

// ── Async cloud POST (FreeRTOS task + queue) ──────────────────────
// cloudPostJSON() can block for up to 8s on a slow/unreachable TLS handshake.
// Running it inside loop() would stall WebSocket/OLED/MQTT servicing, so the
// serialized telemetry JSON is handed to a dedicated task on core 0 instead.
#define CLOUD_BODY_MAX   768
#define CLOUD_QUEUE_LEN  8
struct CloudMsg { char body[CLOUD_BODY_MAX]; };
QueueHandle_t cloudQueue      = nullptr;
TaskHandle_t  cloudTaskHandle = nullptr;

// ── SD ────────────────────────────────────────────────────────────
bool     sdReady      = false;
String   logFile      = "";
String   anomFile     = "/ANOMALY.csv";
uint32_t loggedCount  = 0;
uint32_t anomalyCount = 0;
// Pending queue to defer heavy work out of ESP-NOW callback
#define PENDING_QSZ 8
struct PendingPacket {
  SensorPayload raw;
  SensorData d;
  uint32_t rxMs;
  int rssi;
  uint32_t pktCount;
  uint32_t pktLost;
};
volatile uint8_t pendingHead = 0;
volatile uint8_t pendingTail = 0;
PendingPacket pendingQ[PENDING_QSZ];
static const uint8_t pendingMask = PENDING_QSZ - 1;

// ═════════════════════════════════════════════════════════════════
// PSRAM / History
// ═════════════════════════════════════════════════════════════════

void initPSRAMHistory() {
  if (psramFound()) {
    size_t bytes = HISTORY_PSRAM * sizeof(HistPt);
    history = (HistPt *)ps_malloc(bytes);
    if (history) {
      histMax = HISTORY_PSRAM;
      memset(history, 0, bytes);
      Serial.printf("[PSRAM] History: %d pts (%u KB)\n",
        histMax, (uint32_t)(bytes/1024));
    } else {
      Serial.println("[PSRAM] ps_malloc failed — fallback SRAM");
      history = new HistPt[HISTORY_DEFAULT];
      histMax = HISTORY_DEFAULT;
    }
  } else {
    Serial.println("[WARN] PSRAM not found — check board settings (OPI PSRAM)");
    history = new HistPt[HISTORY_DEFAULT];
    histMax = HISTORY_DEFAULT;
  }
  memset(history, 0, histMax * sizeof(HistPt));
}

// ═════════════════════════════════════════════════════════════════
// SD Card
// ═════════════════════════════════════════════════════════════════

void sdInit() {
  SPI.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  if (!SD.begin(PIN_SD_CS)) {
    Serial.println("[SD] Init failed");
    return;
  }
  Serial.printf("[SD] Card: %llu MB type:%d\n",
    SD.cardSize()/(1024*1024), (int)SD.cardType());

  // Find next unused log file
  for (int n = 1; n < 9999; n++) {
    char fn[16];
    snprintf(fn, sizeof(fn), "/LOG_%04d.csv", n);
    logFile = String(fn);
    if (!SD.exists(logFile)) break;
  }
  File f = SD.open(logFile, FILE_WRITE);
  if (f) {
    f.println(
      "rx_ms,node_id,boot,ax_mpu_g,ay_mpu_g,az_mpu_g,"
      "gx_dps,gy_dps,gz_dps,ax_adxl_g,ay_adxl_g,az_adxl_g,"
      "temp_c,vcap_v,amp_mpu_g,amp_adxl_g,rssi_dbm,pkts,lost,anom_flag"
    );
    f.close();
    Serial.printf("[SD] Log: %s\n", logFile.c_str());
  }
  if (!SD.exists(anomFile)) {
    File af = SD.open(anomFile, FILE_WRITE);
    if (af) {
      af.println("rx_ms,node_id,ax_mpu_g,ay_mpu_g,az_mpu_g,"
                 "ax_adxl_g,ay_adxl_g,az_adxl_g,temp_c,vcap_v,anom_flag,reason");
      af.close();
    }
  }
  sdReady = true;
}

void sdWriteLog(const SensorData &d, uint32_t rxMs) {
  if (!sdReady) return;
  File f = SD.open(logFile, FILE_APPEND);
  if (!f) return;
  f.printf("%lu,%u,%lu,%.4f,%.4f,%.4f,%.2f,%.2f,%.2f,"
           "%.4f,%.4f,%.4f,%.2f,%.3f,%.4f,%.4f,%d,%lu,%lu,%d\n",
    rxMs, d.node_id, d.boot_count,
    d.ax_mpu, d.ay_mpu, d.az_mpu,
    d.gx_mpu, d.gy_mpu, d.gz_mpu,
    d.ax_adxl, d.ay_adxl, d.az_adxl,
    d.temp, d.vcap, d.amp_mpu, d.amp_adxl,
    lastRSSI, packetCount, packetLost, (int)d.anom
  );
  f.close();
  loggedCount++;
}

void sdWriteAnomaly(const SensorData &d, uint32_t rxMs) {
  if (!sdReady || !d.anom) return;
  File af = SD.open(anomFile, FILE_APPEND);
  if (!af) return;
  String why = "";
  if (d.anom & ANOM_VIBRATION) why += "vibration;";
  if (d.anom & ANOM_SHOCK)     why += "shock;";
  if (d.anom & ANOM_TEMP)      why += "thermal;";
  if (d.anom & ANOM_VCAP)      why += "vcap_low;";
  af.printf("%lu,%u,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.2f,%.3f,%d,%s\n",
    rxMs, d.node_id,
    d.ax_mpu, d.ay_mpu, d.az_mpu,
    d.ax_adxl, d.ay_adxl, d.az_adxl,
    d.temp, d.vcap, (int)d.anom, why.c_str()
  );
  af.close();
  anomalyCount++;
}

String sdStatsJson() {
  JsonDocument doc;
  doc["ready"]    = sdReady;
  doc["log_file"] = logFile;
  doc["logged"]   = loggedCount;
  doc["anomalies"]= anomalyCount;
  doc["card_mb"]  = sdReady ? (int)(SD.cardSize()/(1024*1024)) : 0;
  doc["used_mb"]  = sdReady ? (int)(SD.usedBytes()/(1024*1024)) : 0;
  doc["psram_kb"] = psramFound() ? (int)(ESP.getFreePsram()/1024) : 0;
  doc["hist_max"] = histMax;
  String j; serializeJson(doc, j); return j;
}

// ═════════════════════════════════════════════════════════════════
// Decode raw payload → engineering units
// ═════════════════════════════════════════════════════════════════

SensorData decode(const SensorPayload &r) {
  SensorData d;
  d.node_id    = r.node_id;
  d.boot_count = r.boot_count;
  d.status     = r.status;

  // MPU6050: ±2g → 16384 LSB/g; ±250°/s → 131 LSB/°/s
  d.ax_mpu  = r.ax_mpu  / 16384.0f;
  d.ay_mpu  = r.ay_mpu  / 16384.0f;
  d.az_mpu  = r.az_mpu  / 16384.0f;
  d.gx_mpu  = r.gx_mpu  / 131.0f;
  d.gy_mpu  = r.gy_mpu  / 131.0f;
  d.gz_mpu  = r.gz_mpu  / 131.0f;

  // ADXL345: full-res → 3.9 mg/LSB regardless of range
  d.ax_adxl = r.ax_adxl * 0.0039f;
  d.ay_adxl = r.ay_adxl * 0.0039f;
  d.az_adxl = r.az_adxl * 0.0039f;

  // DS18B20: 9-bit raw → ×0.0625 = °C
  d.temp    = (r.status & 0x04) ? r.temp_raw * 0.0625f : -99.0f;
  d.vcap    = r.vcap_mv / 1000.0f;

  // Derived magnitudes
  d.amp_mpu  = sqrtf(d.ax_mpu*d.ax_mpu + d.ay_mpu*d.ay_mpu);
  d.amp_adxl = sqrtf(d.ax_adxl*d.ax_adxl + d.ay_adxl*d.ay_adxl + d.az_adxl*d.az_adxl);

  // Anomaly detection
  d.anom = 0;
  if (d.amp_mpu  > THR_VIBRATION)              d.anom |= ANOM_VIBRATION;
  if (d.amp_adxl > THR_SHOCK)                  d.anom |= ANOM_SHOCK;
  if (d.temp > -98.0f && d.temp >= THR_TEMP)   d.anom |= ANOM_TEMP;
  if (d.vcap < THR_VCAP_LOW)                   d.anom |= ANOM_VCAP;

  return d;
}

String anomalyReason(uint8_t f) {
  String r = "";
  if (f & ANOM_VIBRATION) r += "vibration ";
  if (f & ANOM_SHOCK)     r += "shock ";
  if (f & ANOM_TEMP)      r += "thermal ";
  if (f & ANOM_VCAP)      r += "vcap_low";
  r.trim(); return r;
}

// ═════════════════════════════════════════════════════════════════
// History JSON (for /history endpoint — chart pre-fill on connect)
// ═════════════════════════════════════════════════════════════════

String buildHistoryJson() {
  int pts  = min(histFill, 60);   // Send max 60 pts to browser
  int base = (histIdx + histMax - pts) % histMax;

  JsonDocument doc;
  JsonArray temp  = doc["temp"].to<JsonArray>();
  JsonArray vcap  = doc["vcap"].to<JsonArray>();
  JsonArray ax_m  = doc["ax_m"].to<JsonArray>();
  JsonArray ay_m  = doc["ay_m"].to<JsonArray>();
  JsonArray az_m  = doc["az_m"].to<JsonArray>();
  JsonArray gx    = doc["gx"].to<JsonArray>();
  JsonArray gy    = doc["gy"].to<JsonArray>();
  JsonArray gz    = doc["gz"].to<JsonArray>();
  JsonArray ax_a  = doc["ax_a"].to<JsonArray>();
  JsonArray ay_a  = doc["ay_a"].to<JsonArray>();
  JsonArray az_a  = doc["az_a"].to<JsonArray>();

  for (int i = 0; i < pts; i++) {
    int idx = (base + i) % histMax;
    const HistPt &h = history[idx];
    temp.add(h.temp);
    vcap.add(h.vcap);
    ax_m.add(h.ax_mpu);
    ay_m.add(h.ay_mpu);
    az_m.add(h.az_mpu);
    gx.add(h.gx_mpu);
    gy.add(h.gy_mpu);
    gz.add(h.gz_mpu);
    ax_a.add(h.ax_adxl);
    ay_a.add(h.ay_adxl);
    az_a.add(h.az_adxl);
  }
  String out; serializeJson(doc, out); return out;
}

// ═════════════════════════════════════════════════════════════════
// Cloud HTTPS POST — JSON body (matches server/api/sensor-data.php)
//
// Sends the SAME field set as the WebSocket/MQTT telemetry JSON so the
// public dashboard (piezorail.online) and the local dashboard see identical
// data. Basic Auth (CLOUD_USER:CLOUD_PASS); TLS verify skipped when
// CLOUD_INSECURE is true (dev). Always called from the cloudTask, never loop().
// ═════════════════════════════════════════════════════════════════

bool cloudPostJSON(const char *jsonBody) {
  if (!CLOUD_ENABLE || WiFi.status() != WL_CONNECTED) return false;

  WiFiClientSecure client;
  if (CLOUD_INSECURE) {
    client.setInsecure();
  } else {
#if defined(USE_CLOUD_CA)
    client.setCACert(CLOUD_CA_PEM);
#else
    Serial.println("[HTTPS] CLOUD_INSECURE=false requires USE_CLOUD_CA + cloud_ca.h");
    return false;
#endif
  }

  HTTPClient http;
  String url = String("https://") + CLOUD_HOST + ":" + String(CLOUD_PORT) + CLOUD_PATH;
  http.setConnectTimeout(8000);
  http.setTimeout(8000);

  if (!http.begin(client, url)) {
    Serial.println("[HTTPS] begin() failed");
    cloudOk = false;
    cloudFails++;
    return false;
  }

  http.setAuthorization(CLOUD_USER, CLOUD_PASS);
  http.addHeader("Content-Type", "application/json");

  int code = http.POST((uint8_t *)jsonBody, strlen(jsonBody));
  http.end();

  if (code == 200) {
    cloudOk = true;
    cloudPosts++;
    return true;
  }

  cloudOk = false;
  cloudFails++;
  Serial.printf("[HTTPS] POST failed code=%d\n", code);
  return false;
}

// FreeRTOS task: drains the cloud queue and performs the blocking POST off
// the main loop. Pinned to core 0 (Arduino loop runs on core 1).
void cloudTask(void *param) {
  CloudMsg msg;
  for (;;) {
    if (xQueueReceive(cloudQueue, &msg, portMAX_DELAY) == pdTRUE) {
      cloudPostJSON(msg.body);
    }
  }
}

// ═════════════════════════════════════════════════════════════════
// Shared telemetry JSON builder — serialized ONCE per packet, then
// reused for WebSocket broadcast, MQTT publish, and cloud POST.
// (Previously the same payload was serialized separately for WS and MQTT.)
// ═════════════════════════════════════════════════════════════════

void buildTelemetryDoc(JsonDocument &doc, const PendingPacket &pkt) {
  doc["node"]    = pkt.d.node_id;
  doc["boot"]    = pkt.d.boot_count;
  doc["ax_m"]    = pkt.d.ax_mpu;
  doc["ay_m"]    = pkt.d.ay_mpu;
  doc["az_m"]    = pkt.d.az_mpu;
  doc["gx"]      = pkt.d.gx_mpu;
  doc["gy"]      = pkt.d.gy_mpu;
  doc["gz"]      = pkt.d.gz_mpu;
  doc["ax_a"]    = pkt.d.ax_adxl;
  doc["ay_a"]    = pkt.d.ay_adxl;
  doc["az_a"]    = pkt.d.az_adxl;
  doc["temp"]    = pkt.d.temp;
  doc["vcap"]    = pkt.d.vcap;
  doc["amp_m"]   = pkt.d.amp_mpu;
  doc["amp_a"]   = pkt.d.amp_adxl;
  doc["anom"]    = (bool)(pkt.d.anom != 0);
  doc["abits"]   = pkt.d.anom;
  doc["why"]     = anomalyReason(pkt.d.anom);
  doc["status"]  = pkt.d.status;
  doc["rssi"]    = pkt.rssi;
  doc["pkts"]    = pkt.pktCount;
  doc["lost"]    = pkt.pktLost;
  doc["ts"]      = pkt.rxMs;
  doc["sd_ok"]   = sdReady;
  doc["logged"]  = loggedCount;
  doc["anom_cnt"]= anomalyCount;
  doc["hist_len"]= histFill;
  doc["mqtt_ok"] = mqttOk;
  doc["cloud_ok"]= cloudOk;
  doc["cloud_posts"] = cloudPosts;
  doc["cloud_fails"] = cloudFails;
  doc["psram_kb"]= psramFound() ? (int)(ESP.getFreePsram()/1024) : 0;
}

// ═════════════════════════════════════════════════════════════════
// MQTT
// ═════════════════════════════════════════════════════════════════

// Publishes the already-serialized telemetry JSON (built once in loop()).
// telemetry topic always; anomaly topic additionally when an anomaly is set.
void mqttPublishJson(uint16_t node, bool anom, const String &json) {
  if (!mqtt.connected()) return;

  char topic[64];
  snprintf(topic, sizeof(topic), "%s/%u/telemetry", MQTT_TOPIC_BASE, node);
  mqtt.publish(topic, (const uint8_t*)json.c_str(), json.length(), false);

  if (anom) {
    snprintf(topic, sizeof(topic), "%s/%u/anomaly", MQTT_TOPIC_BASE, node);
    mqtt.publish(topic, (const uint8_t*)json.c_str(), json.length(), false);
  }
}

void mqttLoop() {
  if (strlen(STA_SSID) == 0 || WiFi.status() != WL_CONNECTED) return;
  mqtt.loop();

  static uint32_t lastAttempt = 0;
  if (!mqtt.connected() && millis() - lastAttempt > 5000) {
    lastAttempt = millis();
    bool ok = strlen(MQTT_USER) > 0
      ? mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASS_STR)
      : mqtt.connect(MQTT_CLIENT_ID);
    if (ok) {
      mqttOk = true;
      char topic[64];
      snprintf(topic, sizeof(topic), "%s/status", MQTT_TOPIC_BASE);
      mqtt.publish(topic, MQTT_CLIENT_ID " online");
      Serial.println("[MQTT] Connected to " MQTT_BROKER);
    } else {
      mqttOk = false;
      Serial.printf("[MQTT] Failed rc=%d\n", mqtt.state());
    }
  }
  mqttOk = mqtt.connected();
}

// ═════════════════════════════════════════════════════════════════
// ESP-NOW callback
// ═════════════════════════════════════════════════════════════════

void onDataReceive(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  if (len != sizeof(SensorPayload)) {
    packetLost++;
    Serial.printf("[ESP-NOW] Bad length %d (expected %d)\n", len, (int)sizeof(SensorPayload));
    return;
  }

  SensorPayload raw;
  memcpy(&raw, data, sizeof(SensorPayload));

  // Packet loss estimation via timestamp gap
  if (lastTxTs != 0 && raw.boot_count == 0) {
    // boot_count reset = transmitter rebooted, not a lost packet
  }
  lastTxTs = raw.boot_count;
  packetCount++;
  lastRSSI = info->rx_ctrl->rssi;
  lastRxMs = millis();
  hasData  = true;

  latest = decode(raw);

  // History ring buffer
  if (history) {
    history[histIdx] = {
      latest.temp, latest.vcap,
      latest.ax_mpu,  latest.ay_mpu,  latest.az_mpu,
      latest.gx_mpu,  latest.gy_mpu,  latest.gz_mpu,
      latest.ax_adxl, latest.ay_adxl, latest.az_adxl,
      lastRxMs
    };
    histIdx  = (histIdx + 1) % histMax;
    if (histFill < histMax) histFill++;
  }

  // LED blink
  digitalWrite(PIN_LED_RX, HIGH);
  ledOffAt = millis() + 80;

  // Buzzer on anomaly
  if (latest.anom) {
    digitalWrite(PIN_BUZZER, HIGH);
    buzzerActive = true;
    buzzerUntil  = millis() + 600;
  }

  // Defer heavy I/O: push sample to pending queue for processing in loop()
  {
    uint8_t nt = (pendingTail + 1) & pendingMask;
    if (nt != pendingHead) {
      pendingQ[pendingTail].raw = raw;
      pendingQ[pendingTail].d = latest;
      pendingQ[pendingTail].rxMs = lastRxMs;
      pendingQ[pendingTail].rssi = lastRSSI;
      pendingQ[pendingTail].pktCount = packetCount;
      pendingQ[pendingTail].pktLost = packetLost;
      pendingTail = nt;
    } else {
      // queue full; drop sample and count loss
      packetLost++;
    }
  }
}

// ═════════════════════════════════════════════════════════════════
// OLED (4 pages, 3s rotation)
// ═════════════════════════════════════════════════════════════════

void drawBar(int x, int y, int w, int h, float r) {
  display.drawRect(x, y, w, h, SSD1306_WHITE);
  int f = (int)(constrain(r, 0, 1) * (w-2));
  if (f > 0) display.fillRect(x+1, y+1, f, h-2, SSD1306_WHITE);
}

void oledHeader(const char *t, bool live) {
  display.fillRect(0, 0, 128, 11, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK);
  display.setCursor(2, 2); display.print(t);
  display.setCursor(98, 2); display.print(live ? "LIVE" : "WAIT");
  display.setTextColor(SSD1306_WHITE);
}

// Page 0: Temperature, Vcap, RSSI, Packets
void oledPage0() {
  display.setCursor(0, 13); display.print("Tmp");
  display.setCursor(22, 13);
  if (latest.temp <= -98) display.print("N/A");
  else { display.print(latest.temp, 1); display.print("C"); }
  drawBar(72, 12, 54, 9, latest.temp <= -98 ? 0 : latest.temp / 100.0f);
  display.setCursor(0, 25); display.print("Vcap");
  display.setCursor(28, 25); display.print(latest.vcap, 2); display.print("V");
  drawBar(72, 24, 54, 9, latest.vcap / 5.0f);
  display.setCursor(0, 37); display.print("RSSI");
  display.setCursor(28, 37); display.print(lastRSSI); display.print("dBm");
  display.setCursor(0, 49); display.print("Pkts"); display.setCursor(28, 49);
  display.print(packetCount);
  display.setCursor(72, 49); display.print(mqttOk ? "MQTT:OK" : "MQTT:--");
}

// Page 1: MPU6050 Accelerometer
void oledPage1() {
  display.setCursor(0, 13); display.print("MPU6050 Accel");
  display.setCursor(0, 25); display.print("aX"); display.setCursor(18, 25);
  display.print(latest.ax_mpu, 3); display.print("g");
  display.setCursor(0, 37); display.print("aY"); display.setCursor(18, 37);
  display.print(latest.ay_mpu, 3); display.print("g");
  display.setCursor(0, 49); display.print("aZ"); display.setCursor(18, 49);
  display.print(latest.az_mpu, 3); display.print("g");
  display.setCursor(82, 25); display.print("|a|");
  display.setCursor(82, 37); display.print(latest.amp_mpu, 3);
}

// Page 2: MPU6050 Gyroscope
void oledPage2() {
  display.setCursor(0, 13); display.print("MPU6050 Gyro");
  display.setCursor(0, 25); display.print("gX"); display.setCursor(18, 25);
  display.print(latest.gx_mpu, 1); display.print("d/s");
  display.setCursor(0, 37); display.print("gY"); display.setCursor(18, 37);
  display.print(latest.gy_mpu, 1); display.print("d/s");
  display.setCursor(0, 49); display.print("gZ"); display.setCursor(18, 49);
  display.print(latest.gz_mpu, 1); display.print("d/s");
}

// Page 3: ADXL345
void oledPage3() {
  display.setCursor(0, 13); display.print("ADXL345 Accel");
  display.setCursor(0, 25); display.print("aX"); display.setCursor(18, 25);
  display.print(latest.ax_adxl, 3); display.print("g");
  display.setCursor(0, 37); display.print("aY"); display.setCursor(18, 37);
  display.print(latest.ay_adxl, 3); display.print("g");
  display.setCursor(0, 49); display.print("aZ"); display.setCursor(18, 49);
  display.print(latest.az_adxl, 3); display.print("g");
  display.setCursor(82, 25); display.print("|a|");
  display.setCursor(82, 37); display.print(latest.amp_adxl, 3);
  // SD / anomaly status bottom bar
  if (latest.anom) {
    display.fillRect(0, 56, 128, 8, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setCursor(2, 57);
    display.print("!! " + anomalyReason(latest.anom));
    display.setTextColor(SSD1306_WHITE);
  }
}

void updateOLED() {
  bool live = hasData && (millis() - lastRxMs < 5000);
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  if (live && millis() - lastRotate > 3000) {
    oledPage   = (oledPage + 1) % 4;
    lastRotate = millis();
  }

  const char *titles[] = {
    "Overview 1/4", "MPUAccel 2/4",
    "MPU Gyro 3/4", "ADXL345  4/4"
  };
  oledHeader(titles[oledPage], live);

  if (!live) {
    display.setCursor(8, 22); display.print("Waiting for TX...");
    display.setCursor(0, 36); display.print(AP_SSID);
    display.setCursor(0, 48);
    display.print("SD:"); display.print(sdReady ? "OK" : "--");
    display.print(" MQTT:"); display.print(mqttOk ? "OK" : "--");
    display.setCursor(0, 56);
    display.print("PSR:"); display.print(psramFound() ? "OK" : "NO");
    display.display(); return;
  }

  switch (oledPage) {
    case 0: oledPage0(); break;
    case 1: oledPage1(); break;
    case 2: oledPage2(); break;
    case 3: oledPage3(); break;
  }

  if (latest.anom && oledPage != 3) {
    display.fillRect(0, 56, 128, 8, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
    display.setCursor(2, 57);
    display.print("!! " + anomalyReason(latest.anom));
    display.setTextColor(SSD1306_WHITE);
  }
  display.display();
}

// ═════════════════════════════════════════════════════════════════
// Setup
// ═════════════════════════════════════════════════════════════════

void setup() {
  Serial.begin(115200);
  delay(400);
  Serial.println("\n[INFO] PiezoRail Receiver v5.0 — Goutech ESP32-S3 N16R8");
  Serial.printf("[INFO] %s Rev%d %dMHz %dKB heap\n",
    ESP.getChipModel(), ESP.getChipRevision(),
    getCpuFrequencyMhz(), ESP.getFreeHeap()/1024);

  pinMode(PIN_LED_RX, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_LED_RX, LOW);
  digitalWrite(PIN_BUZZER, LOW);

  Wire.begin(PIN_SDA, PIN_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C))
    Serial.println("[ERROR] OLED not found");

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(4,  2); display.print("PiezoRail RX v5.0");
  display.setCursor(4, 14); display.print("N16R8 16MB/8MB");
  display.setCursor(4, 26); display.print("Init PSRAM...");
  display.display();

  initPSRAMHistory();

  display.setCursor(4, 38);
  display.print("Hist:"); display.print(histMax); display.print("pts");
  display.display();
  delay(400);

  display.setCursor(4, 50); display.print("Init SD...");
  display.display();
  sdInit();

  display.clearDisplay();
  display.setCursor(4, 2); display.print("SD:");
  display.print(sdReady ? logFile : "no card");
  display.display();
  delay(400);

  // WiFi: AP always; STA only when STA_SSID is set
  if (strlen(STA_SSID) > 0) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_SSID, AP_PASS);
    WiFi.begin(STA_SSID, STA_PASS);
    Serial.print("[WiFi] Connecting STA");
    for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) {
      delay(500); Serial.print(".");
    }
    Serial.println();
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("[WiFi] STA: %s\n", WiFi.localIP().toString().c_str());
      mqtt.setServer(MQTT_BROKER, MQTT_PORT);
      mqtt.setBufferSize(1024);  // Holds the full telemetry JSON + topic
    } else {
      Serial.println("[WiFi] STA failed — AP only, no MQTT");
    }
  } else {
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_SSID, AP_PASS);
  }

  Serial.printf("[WiFi] AP: %s  IP: %s\n",
    AP_SSID, WiFi.softAPIP().toString().c_str());

  // ESP-NOW (must be after WiFi.mode)
  // Channel is determined by STA connection; use /channel endpoint to check.
  // In AP-only mode: channel defaults to 1 (set explicitly below).
  if (WiFi.status() != WL_CONNECTED) {
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);
  }
  if (esp_now_init() != ESP_OK)
    Serial.println("[ERROR] ESP-NOW init failed");
  else {
    esp_now_register_recv_cb(onDataReceive);
    Serial.println("[ESP-NOW] Ready");
  }

  uint8_t ch; wifi_second_chan_t sc;
  esp_wifi_get_channel(&ch, &sc);
  Serial.printf("[INFO] RX MAC: %s  Channel: %u\n",
    WiFi.macAddress().c_str(), ch);

  // WebSocket
  ws.onEvent([](AsyncWebSocket*, AsyncWebSocketClient *c,
                AwsEventType t, void*, uint8_t*, size_t) {
    if (t == WS_EVT_CONNECT)
      Serial.printf("[WS] Client %u connected\n", c->id());
  });
  server.addHandler(&ws);

  // HTTP routes
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *r) {
    r->send_P(200, "text/html", DASHBOARD_HTML);
  });
  server.on("/history", HTTP_GET, [](AsyncWebServerRequest *r) {
    r->send(200, "application/json", buildHistoryJson());
  });
  server.on("/sdstats", HTTP_GET, [](AsyncWebServerRequest *r) {
    r->send(200, "application/json", sdStatsJson());
  });
  server.on("/channel", HTTP_GET, [](AsyncWebServerRequest *r) {
    uint8_t ch2; wifi_second_chan_t sc2;
    esp_wifi_get_channel(&ch2, &sc2);
    r->send(200, "application/json",
      "{\"ch\":"+String(ch2)+",\"mac\":\""+WiFi.macAddress()+"\"}");
  });
  server.on("/download/log", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (!sdReady) { r->send(503, "text/plain", "SD not ready"); return; }
    r->send(SD, logFile, "text/csv", true);
  });
  server.on("/download/anomaly", HTTP_GET, [](AsyncWebServerRequest *r) {
    if (!sdReady) { r->send(503, "text/plain", "SD not ready"); return; }
    r->send(SD, anomFile, "text/csv", true);
  });

  // Async cloud POST task — offloads blocking HTTPS from loop() (core 0).
  cloudQueue = xQueueCreate(CLOUD_QUEUE_LEN, sizeof(CloudMsg));
  if (cloudQueue) {
    // 10 KB stack — WiFiClientSecure/mbedTLS handshake is stack-hungry.
    xTaskCreatePinnedToCore(cloudTask, "cloudTask", 10240, NULL, 1,
                            &cloudTaskHandle, 0);
    Serial.println("[CLOUD] Async POST task started (core 0)");
  } else {
    Serial.println("[CLOUD] Queue alloc failed — cloud disabled");
  }

  server.begin();
  Serial.println("[INFO] Server started");
  Serial.println("[INFO] Dashboard   : http://192.168.4.1");
  Serial.println("[INFO] Channel info: http://192.168.4.1/channel");
  Serial.println("[INFO] Log download: http://192.168.4.1/download/log");

  display.clearDisplay();
  display.setCursor(4,  2); display.print("PiezoRail RX v5.0");
  display.setCursor(4, 14); display.print(AP_SSID);
  display.setCursor(4, 26); display.print("192.168.4.1");
  display.setCursor(4, 38);
  display.print("SD:"); display.print(sdReady ? "OK" : "none");
  display.print("  PSR:"); display.print(psramFound() ? "OK" : "NO");
  display.setCursor(4, 50); display.print("Waiting for TX...");
  display.display();
}

// ═════════════════════════════════════════════════════════════════
// Loop
// ═════════════════════════════════════════════════════════════════

void loop() {
  uint32_t now = millis();

  // LED/buzzer timing
  if (digitalRead(PIN_LED_RX) && now >= ledOffAt)
    digitalWrite(PIN_LED_RX, LOW);
  if (buzzerActive && now >= buzzerUntil) {
    digitalWrite(PIN_BUZZER, LOW);
    buzzerActive = false;
  }

  ws.cleanupClients();
  mqttLoop();

  // Process deferred packets queued by onDataReceive()
  while (pendingHead != pendingTail) {
    uint8_t idx = pendingHead;
    PendingPacket pkt = pendingQ[idx];
    pendingHead = (pendingHead + 1) & pendingMask;

    // SD log
    sdWriteLog(pkt.d, pkt.rxMs);
    if (pkt.d.anom) sdWriteAnomaly(pkt.d, pkt.rxMs);

    // ── Serialize telemetry ONCE, reuse for WS + MQTT + cloud ───────
    JsonDocument doc;
    buildTelemetryDoc(doc, pkt);
    String json;
    serializeJson(doc, json);

    // WebSocket push (local dashboard)
    ws.textAll(json);

    // MQTT publish (same JSON)
    mqttPublishJson(pkt.d.node_id, pkt.d.anom != 0, json);

    // Cloud HTTPS forward — non-blocking: hand JSON to the cloudTask.
    if (cloudQueue && json.length() < CLOUD_BODY_MAX) {
      CloudMsg m;
      strncpy(m.body, json.c_str(), CLOUD_BODY_MAX - 1);
      m.body[CLOUD_BODY_MAX - 1] = '\0';
      xQueueSend(cloudQueue, &m, 0);  // drop if queue full; never block loop
    }
  }

  // OLED @ 4Hz
  static uint32_t lastOled = 0;
  if (now - lastOled >= 250) { lastOled = now; updateOLED(); }

  // Serial heartbeat @ 2s
  static uint32_t lastLog = 0;
  if (hasData && now - lastLog >= 2000) {
    lastLog = now;
    Serial.printf(
      "[RX] #%lu node:%u Tmp:%.1f Vcap:%.2f "
      "aMPU:%.3f aADXL:%.3f RSSI:%d "
      "SD:%s MQTT:%s hist:%d/%d\n",
      packetCount, latest.node_id,
      latest.temp, latest.vcap,
      latest.amp_mpu, latest.amp_adxl,
      lastRSSI,
      sdReady ? "OK" : "--",
      mqttOk  ? "OK" : "--",
      histFill, histMax
    );
  }
}
