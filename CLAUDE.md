# CLAUDE.md — PiezoRail Dashboard Project Context

> **Untuk Claude Code:** Baca file ini sebelum mengerjakan APAPUN terkait dashboard PiezoRail.
> File ini adalah satu-satunya sumber kebenaran untuk arsitektur, hardware, dan konvensi proyek.

---

## 1. Identitas Proyek

| Field | Value |
|-------|-------|
| **Nama Proyek** | PiezoRail |
| **Deskripsi** | Sistem pemantauan struktural rel kereta api berbasis IoT dengan pemanenan energi piezoelektrik |
| **Tim** | Perzolex — SMA Taruna Nusantara Kampus Malang |
| **Target Event** | SHIE 2026 (Shanghai, 11–13 Juni 2026) |
| **Prestasi** | 🥈 Silver WSEEC 2025 · 🥇 Gold ISIF 2025 · 🥇 Gold MTE 2026 |
| **Dashboard File** | Single-file HTML (`index.html` atau `dashboard.html`) |

---

## 2. Arsitektur Hardware

### 2.1 Gateway
| Parameter | Value |
|-----------|-------|
| **Board** | ESP32-S3 (GOOUUU S3 N16R8) |
| **Role** | Penerima data ESP-NOW dari semua sensor node |
| **Flash/RAM** | 16MB Flash / 8MB PSRAM |
| **Koneksi ke PC** | USB Serial (via CH343P) atau USB Native |

### 2.2 Sensor Nodes
| Parameter | Value |
|-----------|-------|
| **Board** | Seeed Studio XIAO ESP32-C6 |
| **Jumlah Unit** | 8 unit (S01 – S08) |
| **Role** | Mengukur getaran + memanen energi piezo, kirim via ESP-NOW |

### 2.3 Sensor IMU per Node (Dual-IMU)
| Sensor | Interface | Address | Data |
|--------|-----------|---------|------|
| **MPU6050** | I²C | `0x68` | ax, ay, az (g), gx, gy, gz (°/s), temp (°C) |
| **ADXL345** | I²C | `0x53` | ax, ay, az (13-bit high-res, mg) |

### 2.4 Energy Harvesting per Node
| Komponen | Detail |
|----------|--------|
| Transduser | PZT Ceramic Disk |
| IC Harvesting | LTC3588-1 |
| Storage | Supercapacitor 1F |
| Output | 3.3V DC regulated |
| Peak per unit | 568 mW |

### 2.5 Segmentasi Jalur
```
Segment A: S01, S02
Segment B: S03, S04
Segment C: S05, S06
Segment D: S07, S08
```
> **Catatan:** 8 sensor = 8 titik rel, bukan split kiri/kanan. Setiap node = satu unit dual-IMU.

---

## 3. Format Data (JSON Packet)

### 3.1 Format Packet dari Sensor Node ke Gateway
```json
{
  "id": "S01",
  "seg": "A",
  "mpu": {
    "ax": 0.012,
    "ay": -0.003,
    "az": 1.001,
    "gx": 0.05,
    "gy": -0.02,
    "gz": 0.01,
    "t_c": 28.5
  },
  "adxl": {
    "ax": 15,
    "ay": -8,
    "az": 256
  },
  "energy": {
    "voltage_mv": 3280,
    "power_mw": 42.5
  },
  "ts": 1748123456
}
```

### 3.2 Field Reference
| Field | Unit | Range Normal |
|-------|------|-------------|
| `mpu.ax/ay/az` | g | ±16g |
| `mpu.gx/gy/gz` | °/s | ±2000°/s |
| `mpu.t_c` | °C | 20–45°C |
| `adxl.ax/ay/az` | mg (raw 13-bit) | ±16g |
| `energy.voltage_mv` | mV | 2800–3600 |
| `energy.power_mw` | mW | 0–568 |
| `ts` | Unix timestamp | — |

---

## 4. Protokol Komunikasi

| Layer | Teknologi |
|-------|-----------|
| **Node → Gateway** | ESP-NOW (WiFi 2.4GHz, no router needed) |
| **Gateway → Dashboard** | USB Serial (baud 115200) atau WebSocket |
| **Data Mode** | Real-time stream + simulasi (demo/offline mode) |

---

## 5. Arsitektur Dashboard

### 5.1 Tech Stack
```
Single-file HTML
├── CSS (embedded, CSS variables untuk theming)
├── JavaScript (vanilla + libraries via CDN)
│   ├── Leaflet.js     → Geographic map
│   ├── Three.js r128  → 3D visualization
│   └── jsPDF          → Report export
└── Web APIs
    └── Web Vibration API (haptic feedback mobile)
```

> ⚠️ **PENTING:** Three.js yang digunakan adalah **r128**. `THREE.OrbitControls` TIDAK tersedia langsung — import via CDN addons. JANGAN gunakan `THREE.CapsuleGeometry` (baru ada di r142+). Gunakan `CylinderGeometry` atau `SphereGeometry`.

### 5.2 CDN yang Diizinkan
```html
<!-- Three.js r128 -->
<script src="https://cdnjs.cloudflare.com/ajax/libs/three.js/r128/three.min.js"></script>
<script src="https://cdn.jsdelivr.net/npm/three@0.128.0/examples/js/controls/OrbitControls.js"></script>

<!-- Leaflet.js -->
<link rel="stylesheet" href="https://unpkg.com/leaflet@1.9.4/dist/leaflet.css"/>
<script src="https://unpkg.com/leaflet@1.9.4/dist/leaflet.js"></script>

<!-- jsPDF -->
<script src="https://cdnjs.cloudflare.com/ajax/libs/jspdf/2.5.1/jspdf.umd.min.js"></script>
```

### 5.3 Konvensi Naming JS
```javascript
// Sensor state object
const sensorData = {
  S01: { seg: 'A', mpu: {...}, adxl: {...}, energy: {...}, hasRealData: false },
  // ...S08
};

// hasRealData flag — PENTING
// false  → node belum kirim data real, tampilkan 0 atau '--'
// true   → node aktif, ikutkan dalam kalkulasi agregat
```

> ⚠️ **RULE KRITIS:** Kalkulasi agregat (rata-rata energi, total power, dll) HANYA melibatkan node dengan `hasRealData: true`. Ini mensimulasikan kondisi nyata di mana hanya 1 node prototype yang aktif.

---

## 6. Fitur Dashboard yang Sudah Ada

> **Jangan rebuild dari nol** kecuali diminta. Tambahkan/modifikasi fitur yang ada.

### 6.1 Panel & Fitur Aktif
| Fitur | Deskripsi |
|-------|-----------|
| **Scenario Scripting** | 4 sequence scenario (normal, anomali, KRL lewat, maintenance) |
| **FFT Spectrum Analyzer** | Cooley-Tukey 512-point, pilihan windowing, highlight piezo band (5–7 Hz) |
| **Oscilloscope** | Real-time waveform, toggle Kalman filter |
| **Kiosk/Presentation Mode** | 5 slide auto-rotating untuk expo SHIE 2026 |
| **Geographic Map** | Leaflet.js, animasi marker kereta bergerak |
| **3D Track Visualization** | Three.js r128, 8 sensor sphere, animasi 3-car KRL train, 4 camera preset |
| **Historical Overlay Charts** | Perbandingan data historis |
| **Energy Heatmap** | Grid 8 segmen × 24 jam |
| **Predictive Maintenance Score** | Algoritma weighted scoring |
| **Train Speed Calculator** | SVG circular gauge |

### 6.2 Mode Data
```
Demo Mode  → Data simulasi (semua sensor aktif, nilai realistis)
Real Mode  → Data dari serial/WebSocket, non-aktif sensor = 0
```
Saat switch ke Real Mode: **semua nilai di-zero dulu**, lalu update saat data masuk.

---

## 7. Bug yang Sudah Diperbaiki (Jangan Ulangi!)

| Bug | Fix |
|-----|-----|
| Duplicate `const` identifier | Gunakan `let` atau pastikan tidak ada redeclaration di scope yang sama |
| Function hoisting override | Deklarasi function `expression` bukan `declaration` jika ingin override |
| Colspan mismatch di tabel | Hitung ulang colspan sebelum render |
| `downloadReport()` selalu output `.txt` | Branch by format: PDF→jsPDF, CSV→full IMU columns, JSON→structured payload; gunakan DOM anchor + `URL.createObjectURL()` + revoke setelah download |

---

## 8. Design System

### 8.1 Color Palette (Dark Theme)
```css
:root {
  /* Background */
  --bg-primary:    #07090c;
  --bg-surface:    #0c1118;
  --bg-card:       #0d1520;

  /* Border */
  --border-main:   #1a2e20;
  --border-subtle: #182a18;

  /* Accent — PiezoRail Green */
  --accent:        #33dd77;
  --accent-dim:    #2a7a4a;
  --accent-glow:   rgba(51, 221, 119, 0.15);

  /* Text */
  --text-primary:  #e4f0e4;
  --text-secondary:#b8ccb8;
  --text-muted:    #4a6a5a;

  /* Status */
  --ok:    #33dd77;
  --warn:  #ffaa33;
  --crit:  #ff4444;
  --info:  #3a8fff;

  /* Signal Wire Colors (ikuti skematik) */
  --wire-power: #ff4d4d;
  --wire-gnd:   #5a7080;
  --wire-i2c:   #3a8fff;
  --wire-ctrl:  #ff9933;
  --wire-piezo: #bb66ff;
}
```

### 8.2 Typography
```css
/* Monospace untuk data/nilai teknis */
font-family: 'Share Tech Mono', monospace;

/* Sans untuk label dan UI */
font-family: 'Barlow', sans-serif;
```

### 8.3 Komponen Pattern
```css
/* Card standar */
.card {
  background: var(--bg-card);
  border: 1px solid var(--border-main);
  border-radius: 4px;
}

/* Badge/label */
.badge {
  background: #0d2a18;
  border: 1px solid var(--accent-dim);
  font-family: 'Share Tech Mono', monospace;
  font-size: 10px;
  color: var(--accent);
  letter-spacing: 2px;
}
```

---

## 9. Konteks Penggunaan Dashboard

### 9.1 Target Pengguna saat Expo
| Pengguna | Kebutuhan |
|----------|-----------|
| **Juri SHIE 2026** | Data teknis jelas, grafik real-time, novelty terlihat |
| **Visitor Expo** | Visual menarik, mudah dipahami tanpa latar teknis |
| **Mentor/Guru** | Bisa demo tanpa hardware (Demo Mode) |

### 9.2 Kiosk Mode Requirements
- Auto-rotating 5 slide (interval configurable)
- Full-screen friendly
- Tidak perlu keyboard/mouse untuk demo
- Slide: Overview → Live Data → Energy Map → 3D View → Achievement

---

## 10. Cara Kerja Kalman Filter (Oscilloscope)

```
Kalman sederhana 1D:
  Q = process noise variance  (default: 0.001)
  R = measurement noise variance (default: 0.1)
  P = error covariance
  K = Kalman gain = P / (P + R)
  x_est = x_est + K * (measurement - x_est)
  P = (1 - K) * P + Q
```

---

## 11. FFT Implementation Reference

```javascript
// Cooley-Tukey FFT, 512-point
// Input: Float32Array of accelerometer samples (az dari MPU6050)
// Output: magnitude spectrum array
// Sample rate: 100 Hz (asumsi)
// Piezo band highlight: 5–7 Hz (bins 25–35 pada 512-point @ 100Hz)
// Windowing options: Hanning, Hamming, Blackman, Rectangular
```

---

## 12. Perintah Umum & Interpretasinya

| Perintah User | Artinya |
|---------------|---------|
| "tambah fitur X ke dashboard" | Tambahkan ke file HTML yang ada, jangan buat file baru |
| "perbaiki bug Y" | Cari dan fix di file yang ada, jelaskan baris mana yang diubah |
| "buat panel baru Z" | Tambahkan panel/section baru dengan desain konsisten |
| "update sensor ke S0X" | Sesuaikan data structure dan rendering untuk node tersebut |
| "demo mode" | Gunakan data simulasi realistis (nilai tidak semua nol) |
| "real mode" | Data dari serial, node inactive = 0, `hasRealData` = false |
| "single build" | Deliver semua yang diminta dalam SATU file lengkap |

---

## 13. Rules Absolut

1. **JANGAN** rebuild dari nol kecuali user bilang "buat ulang dari awal"
2. **JANGAN** ganti Three.js ke versi lain (tetap r128)
3. **JANGAN** split jadi multi-file kecuali diminta
4. **SELALU** pertahankan Dark Theme dengan color palette di atas
5. **SELALU** zero-out nilai sensor yang `hasRealData: false` dalam kalkulasi agregat
6. **SELALU** test mental untuk duplicate `const` sebelum deliver
7. **SELALU** branch format di `downloadReport()` (PDF / CSV / JSON berbeda logic)
8. **JANGAN** gunakan `THREE.CapsuleGeometry` atau `THREE.OrbitControls` tanpa CDN addon

---

## 14. Referensi Teknis Singkat

| Parameter | Value |
|-----------|-------|
| KRL wheel-pass frequency | 5–7 Hz |
| Peak power per unit | 568 mW |
| Energy per km/day | 0.5 kWh |
| Field validation | r = 0.87 correlation (30-day) |
| Protocol | ESP-NOW (no router) |
| Baud rate Serial | 115200 |
| Node ID format | `S01` – `S08` |
| Segment format | `A` – `D` |

---

*Terakhir diperbarui: Mei 2026 — oleh Radit / Tim Perzolex*
*Event target: SHIE 2026, Shanghai, 11–13 Juni 2026*
