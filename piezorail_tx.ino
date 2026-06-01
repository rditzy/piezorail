/*
 * PiezoRail — ESP32-C6 Transmitter
 * Sensors  : MPU6050 (I2C 0x68), ADXL345 (I2C 0x53), DS18B20 (1-Wire)
 * Power    : Piezo harvester → 1F supercap → MOSFET → sensor rail
 *            100µF cap = decoupling on sensor VCC line
 * TX media : ESP-NOW (no association overhead, ~1ms air-time)
 *
 * Wake cycle:
 *   Boot → ADC voltage check → power sensors → read all → TX → sleep
 *
 * Receiver contract (same packed struct, same byte order):
 *   node_id       uint16  — rail segment identifier
 *   boot_count    uint32  — cumulative wakes (RTC, survives sleep)
 *   ax/ay/az_mpu  int16   — raw accel; ÷16384 = g  (±2g range)
 *   gx/gy/gz_mpu  int16   — raw gyro;  ÷131   = °/s (±250°/s)
 *   ax/ay/az_adxl int16   — raw accel; ×3.9mg = mg  (full-res ±16g)
 *   temp_raw      int16   — raw DS18B20; ×0.0625 = °C
 *   vcap_mv       uint16  — supercap voltage in mV
 *   status        uint8   — bitmask [2:ds18b20 1:adxl345 0:mpu6050]
 *                           1 = sensor OK, 0 = read failed
 */

#include <Arduino.h>
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_sleep.h>

// ─── Pin Map ───────────────────────────────────────────────────────────────
#define PIN_SDA          6
#define PIN_SCL          7
#define PIN_DS18B20      4
#define PIN_MOSFET_GATE  5    // N-ch gate; HIGH = sensor rail ON
#define PIN_VCAP_ADC     2    // Voltage divider: Vcap × (R2/(R1+R2)) → GPIO2
                              // Use R1=R2=100kΩ → ratio=0.5, max Vcap=6.6V safe

// ─── Energy Thresholds ────────────────────────────────────────────────────
#define VCAP_RUN_MIN_MV  2400 // Below this: abort, sleep, wait for recharge
#define VCAP_DIV_RATIO   0.5f // Matches R1=R2 divider
#define ADC_VREF_MV      3300
#define ADC_RESOLUTION   4095

// ─── Sleep Period ─────────────────────────────────────────────────────────
// 30s is a starting point; tune against your harvesting rate.
// At 1F supercap: E = ½CV² → ΔE between 4V→3V ≈ 3.5J.
// One TX cycle consumes ~15mJ (active ~150ms @ 100mA avg).
// 30s gives ample recharge margin on a typical rail vibration source.
#define SLEEP_US         (30ULL * 1000000ULL)

// ─── I2C Addresses ────────────────────────────────────────────────────────
#define MPU6050_ADDR     0x68
#define ADXL345_ADDR     0x53

// ─── Node Identity ────────────────────────────────────────────────────────
#define NODE_ID          0x0001  // Unique per sensor node; change per unit

// ─── ESP-NOW Channel ────────────────────────────────────────────────────────
// MUST match the receiver's WiFi channel, otherwise packets are silently lost.
// The RX (ESP32-S3) reports its live channel — after the RX boots, open
//   http://192.168.4.1/channel
// and set TX_CHANNEL to the value shown there.
// NOTE: When the RX connects to a router in AP+STA mode it is forced onto the
//       router's channel (often NOT 1). In RX AP-only mode the channel is 1.
#define TX_CHANNEL       1

// ─── Receiver MAC ─────────────────────────────────────────────────────────
// Set this to the actual receiver ESP32 MAC.
// Broadcast (all 0xFF) works for testing but wastes air-time on all peers.
static const uint8_t RECEIVER_MAC[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};

// ─── RTC Memory ───────────────────────────────────────────────────────────
// Survives deep sleep; resets only on power cycle or hard reset.
RTC_DATA_ATTR uint32_t boot_count = 0;

// ─── Payload (packed, matches receiver struct byte-for-byte) ──────────────
typedef struct __attribute__((packed)) {
  uint16_t node_id;
  uint32_t boot_count;
  int16_t  ax_mpu,  ay_mpu,  az_mpu;
  int16_t  gx_mpu,  gy_mpu,  gz_mpu;
  int16_t  ax_adxl, ay_adxl, az_adxl;
  int16_t  temp_raw;
  uint16_t vcap_mv;
  uint8_t  status;          // bit 0=MPU6050, 1=ADXL345, 2=DS18B20
} SensorPayload;             // Total: 29 bytes

// ─── Globals ──────────────────────────────────────────────────────────────
OneWire          oneWire(PIN_DS18B20);
DallasTemperature ds18(&oneWire);
SensorPayload    payload;
volatile bool    tx_done   = false;
volatile bool    tx_ok     = false;

// ══════════════════════════════════════════════════════════════════════════
// Utility
// ══════════════════════════════════════════════════════════════════════════

static uint16_t read_vcap_mv() {
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogRead(PIN_VCAP_ADC);
  float raw = sum / 8.0f;
  // raw/4095 = Vadc/3.3V → Vcap = Vadc / divider_ratio
  return (uint16_t)(raw / ADC_RESOLUTION * ADC_VREF_MV / VCAP_DIV_RATIO);
}

static bool i2c_wr(uint8_t addr, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

static bool i2c_rd(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t len) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, len) != len) return false;
  for (int i = 0; i < len; i++) buf[i] = Wire.read();
  return true;
}

// ══════════════════════════════════════════════════════════════════════════
// MPU6050
// ══════════════════════════════════════════════════════════════════════════

static bool mpu6050_init_read() {
  // WHO_AM_I check
  uint8_t who = 0;
  i2c_rd(MPU6050_ADDR, 0x75, &who, 1);
  if (who != 0x68) return false;

  i2c_wr(MPU6050_ADDR, 0x6B, 0x01); // PWR_MGMT_1: wake, PLL clk=gyro X
  delay(5);
  i2c_wr(MPU6050_ADDR, 0x1C, 0x00); // ACCEL_CONFIG: ±2g
  i2c_wr(MPU6050_ADDR, 0x1B, 0x00); // GYRO_CONFIG:  ±250°/s
  // Note: DLPF left at default (256Hz BW) — single-shot read, no avg needed

  uint8_t buf[14];
  if (!i2c_rd(MPU6050_ADDR, 0x3B, buf, 14)) return false;

  payload.ax_mpu = (int16_t)(buf[0]  << 8 | buf[1]);
  payload.ay_mpu = (int16_t)(buf[2]  << 8 | buf[3]);
  payload.az_mpu = (int16_t)(buf[4]  << 8 | buf[5]);
  // buf[6:7] = on-chip temp — ignored, DS18B20 is more accurate
  payload.gx_mpu = (int16_t)(buf[8]  << 8 | buf[9]);
  payload.gy_mpu = (int16_t)(buf[10] << 8 | buf[11]);
  payload.gz_mpu = (int16_t)(buf[12] << 8 | buf[13]);

  // Sleep MPU before cutting I2C power
  i2c_wr(MPU6050_ADDR, 0x6B, 0x40); // PWR_MGMT_1: sleep bit
  return true;
}

// ══════════════════════════════════════════════════════════════════════════
// ADXL345
// Rationale: ADXL345 provides 13-bit full-res at ±16g with 3.9mg/LSB,
// vs MPU6050 which saturates at ±2g in the default config. Use ADXL345
// for detecting high-amplitude rail impacts; MPU6050 for vibration FFT.
// ══════════════════════════════════════════════════════════════════════════

static bool adxl345_init_read() {
  uint8_t devid = 0;
  i2c_rd(ADXL345_ADDR, 0x00, &devid, 1);
  if (devid != 0xE5) return false;

  i2c_wr(ADXL345_ADDR, 0x31, 0x0B); // DATA_FORMAT: full-res, ±16g, right-justify
  i2c_wr(ADXL345_ADDR, 0x2C, 0x0A); // BW_RATE: 100Hz output, 50Hz BW
  i2c_wr(ADXL345_ADDR, 0x2D, 0x08); // POWER_CTL: measure mode

  delay(2); // Wait one output sample at 100Hz

  uint8_t buf[6];
  if (!i2c_rd(ADXL345_ADDR, 0x32, buf, 6)) return false;

  // ADXL345 is little-endian
  payload.ax_adxl = (int16_t)(buf[1] << 8 | buf[0]);
  payload.ay_adxl = (int16_t)(buf[3] << 8 | buf[2]);
  payload.az_adxl = (int16_t)(buf[5] << 8 | buf[4]);

  i2c_wr(ADXL345_ADDR, 0x2D, 0x00); // POWER_CTL: standby
  return true;
}

// ══════════════════════════════════════════════════════════════════════════
// DS18B20
// 9-bit resolution: 94ms conversion vs 750ms at 12-bit.
// Rail temp is slow-changing; 0.5°C resolution is sufficient.
// ══════════════════════════════════════════════════════════════════════════

static bool ds18b20_read() {
  ds18.begin();
  if (ds18.getDeviceCount() == 0) return false;
  ds18.setResolution(9);
  ds18.requestTemperatures();
  delay(100); // 94ms guaranteed conversion @ 9-bit
  float t = ds18.getTempCByIndex(0);
  if (t == DEVICE_DISCONNECTED_C || t == 85.0f) return false; // 85°C = power-on reset value
  // Store as raw: receiver converts with ×0.0625
  payload.temp_raw = (int16_t)(t / 0.0625f);
  return true;
}

// ══════════════════════════════════════════════════════════════════════════
// ESP-NOW
// Chosen over MQTT/WiFi: no AP association (~1s), no DHCP, no TLS handshake.
// ESP-NOW takes <5ms from esp_now_send() to callback confirmation.
// Receiver handles aggregation and upstream forwarding (MQTT/cloud).
// ══════════════════════════════════════════════════════════════════════════

static void on_sent_cb(const uint8_t *mac, esp_now_send_status_t status) {
  tx_ok   = (status == ESP_NOW_SEND_SUCCESS);
  tx_done = true;
}

static bool espnow_tx() {
  WiFi.mode(WIFI_STA);
  // Disable modem sleep during TX burst — avoids latency spikes
  esp_wifi_set_ps(WIFI_PS_NONE);
  WiFi.disconnect();

  // Lock the radio to the receiver's channel BEFORE esp_now_init().
  // In STA mode (not associated) the channel is free to set; this is what
  // makes peer.channel actually take effect.
  esp_wifi_set_channel(TX_CHANNEL, WIFI_SECOND_CHAN_NONE);

  if (esp_now_init() != ESP_OK) return false;
  esp_now_register_send_cb(on_sent_cb);

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, RECEIVER_MAC, 6);
  peer.channel = TX_CHANNEL; // Must match receiver channel (see /channel endpoint)
  peer.encrypt = false;     // Encryption costs ~0.3ms extra; omit for energy
  if (esp_now_add_peer(&peer) != ESP_OK) {
    esp_now_deinit();
    return false;
  }

  tx_done = false;
  tx_ok   = false;
  esp_now_send(RECEIVER_MAC, (uint8_t *)&payload, sizeof(payload));

  // Spin-wait with hard timeout (500ms)
  uint32_t t0 = millis();
  while (!tx_done && (millis() - t0) < 500);

  esp_now_deinit();
  WiFi.mode(WIFI_OFF);
  return tx_ok;
}

// ══════════════════════════════════════════════════════════════════════════
// SETUP — all logic here; loop() never runs
// ══════════════════════════════════════════════════════════════════════════

void setup() {
  // ── 1. CPU: 80MHz ───────────────────────────────────────────────────────
  // ESP32-C6 runs 160MHz by default. 80MHz halves dynamic power.
  // ESP-NOW TX uses the RF block (fixed power), not CPU clock, so no TX
  // throughput penalty. I2C at 400kHz unaffected at 80MHz.
  setCpuFrequencyMhz(80);

  boot_count++;

  // ── 2. ADC voltage gate ─────────────────────────────────────────────────
  // Check supercap voltage BEFORE powering anything.
  // If not enough charge, abort immediately — saves ~50mA × 200ms = 10mC.
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db); // 0–3.3V range
  uint16_t vcap = read_vcap_mv();

  if (vcap < VCAP_RUN_MIN_MV) {
    // Not enough charge. Sleep and try again.
    esp_sleep_enable_timer_wakeup(SLEEP_US);
    esp_deep_sleep_start();
    // unreachable
  }

  // ── 3. Power sensor rail via MOSFET ─────────────────────────────────────
  // MOSFET gate HIGH → sensor rail ON.
  // The 100µF cap (in parallel on sensor VCC) handles the inrush current
  // when MOSFET turns on, preventing a voltage dip on the supercap that
  // could brown-out the ESP32-C6 (min ~1.71V).
  pinMode(PIN_MOSFET_GATE, OUTPUT);
  digitalWrite(PIN_MOSFET_GATE, HIGH);
  delay(15); // Let sensor VCC stabilize before I2C init

  // ── 4. I2C @ 400kHz ─────────────────────────────────────────────────────
  Wire.begin(PIN_SDA, PIN_SCL, 400000);

  // ── 5. Build payload header ─────────────────────────────────────────────
  memset(&payload, 0, sizeof(payload));
  payload.node_id    = NODE_ID;
  payload.boot_count = boot_count;
  payload.vcap_mv    = vcap;

  // ── 6. Read sensors ─────────────────────────────────────────────────────
  // MPU6050 and ADXL345 are read then put to sleep (I2C standby command)
  // before the MOSFET cuts VCC — clean shutdown reduces glitch current.
  bool ok_mpu  = mpu6050_init_read();
  bool ok_adxl = adxl345_init_read();
  bool ok_ds   = ds18b20_read();

  payload.status = (uint8_t)(ok_mpu  ? 0x01 : 0) |
                   (uint8_t)(ok_adxl ? 0x02 : 0) |
                   (uint8_t)(ok_ds   ? 0x04 : 0);

  // ── 7. Cut sensor power ─────────────────────────────────────────────────
  // Sensors are off during ESP-NOW TX — saves ~5mA × 5ms = negligible,
  // but also protects sensors from RF-induced noise on I2C lines.
  Wire.end();
  digitalWrite(PIN_MOSFET_GATE, LOW);

  // ── 8. Transmit ─────────────────────────────────────────────────────────
  // Only transmit if at least one sensor succeeded.
  // A payload with status=0 would be noise to the receiver.
  if (payload.status != 0) {
    espnow_tx();
    // Transmission result is not checked: on failure, receiver simply
    // misses one packet. The receiver side handles gaps by timestamp.
    // Retry logic would require a second TX cycle — too costly on supercap.
  }

  // ── 9. Deep sleep ───────────────────────────────────────────────────────
  // All peripherals off. ESP32-C6 deep sleep draws ~7µA.
  // GPIO5 (MOSFET gate) is already LOW; output state is held in sleep.
  esp_sleep_enable_timer_wakeup(SLEEP_US);
  esp_deep_sleep_start();
}

void loop() {
  // Intentionally empty. setup() always ends in deep_sleep_start().
}
