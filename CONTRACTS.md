# CONTRACTS.md — Kontrak Antarmuka Terpadu Smart Room Voice & NLP Control

> Dokumen ini adalah **kontrak antarmuka tunggal (Single Source of Truth)** antara seluruh anggota tim Final Project IoT 2026:
> - **Orang 1 (Lead Firmware & FreeRTOS Architect)**: Kerangka SMP Dual-Core ESP32-S3 #1 (`main.cpp`, `MQTTHandler`, `RuleEngine`, `SharedTypes.h`).
> - **Orang 2 (Audio Pipeline, Wake Word & Actuator Specialist)**: `AudioPipeline` (INMP441 WAV PSRAM + `ESP-SR`/PTT + HTTP POST) & `ActuatorDriver` (Relay 2-Ch, IR KY-005, Buzzer/LED).
> - **Orang 3 (Sensor Node, Connectivity & Power Specialist)**: Node Sensor ESP32-S3 #2 (PIR + DHT22 + Deep Sleep + BLE Advertising) & `SensorComm` (BLE Scanner di ESP32-S3 #1).
> - **Orang 4 (Cloud AI Orchestrator, Blynk & Docs Lead)**: Mosquitto Broker, Node-RED (`flows.json`, Gemini Multimodal + retry 1x, Whitelist Validator), FlowFuse Dashboard 2.0, Blynk, & Dokumentasi.
>
> **Jangan ubah kontrak ini secara sepihak.** Setiap perubahan skema/pin/topik wajib dikoordinasikan ke seluruh tim.

---

## 1. Alamat & Konfigurasi Jaringan (Isi Sebelum Demo)

| Item | Nilai Kontrak / Ketentuan |
| :--- | :--- |
| IP Laptop (Node-RED + Broker) | `192.168.___.___` (cek `ipconfig` / `ip a`; **berubah saat ganti Wi-Fi/hotspot!**) |
| MQTT Broker | `<IP-LAPTOP>:1883`, tanpa autentikasi (Mosquitto lokal / dev broker) |
| Node-RED Base URL | `http://<IP-LAPTOP>:1880` |
| FlowFuse Dashboard 2.0 | `http://<IP-LAPTOP>:1880/dashboard` |
| Endpoint Upload Suara (`NODE_RED_VOICE_URL`) | `http://<IP-LAPTOP>:1880/api/voice` |
| Endpoint Perintah Teks | `http://<IP-LAPTOP>:1880/api/text` |
| MQTT Client ID ESP32-S3 #1 | `esp32s3-<4HEX_MAC>` atau `esp32s3-main` (wajib unik, berbeda dari `nodered-smartroom`) |
| Ukuran Buffer `PubSubClient` | Minimal `mqttClient.setBufferSize(512)` (di firmware saat ini `1024` byte) |

---

## 2. Daftar Topik MQTT & Endpoint HTTP

| Topik / Endpoint | Arah | Protokol / QoS | Deskripsi & Penanganan |
| :--- | :--- | :---: | :--- |
| `room/command/now` | Node-RED -> ESP32-S3 #1 | MQTT (QoS 1) | Perintah aktuator langsung (`mode = "immediate"`), masuk `qCmdToActuator` |
| `room/rules/new` | Node-RED -> ESP32-S3 #1 | MQTT (QoS 1) | Menambahkan rule kondisional (`mode = "conditional"`), masuk `qRuleToEngine` |
| `room/rules/clear` | Node-RED -> ESP32-S3 #1 | MQTT (QoS 1) | Payload `"clear"` (atau bebas); mengosongkan seluruh `activeRules[10]` |
| `room/alert/rejected` | Node-RED -> ESP32-S3 #1 | MQTT (QoS 1) | Payload `{"reason":"...","transcript":"..."}`; memicu **Buzzer peringatan** (Skenario 4) |
| `room/status/telemetry` | ESP32-S3 #1 -> Node-RED | MQTT (QoS 1) | Data sensor, jumlah rule aktif, & status aktuator periodik (tiap 5–10 detik) |
| `room/status/feedback` | ESP32-S3 #1 -> Node-RED & Blynk | MQTT (QoS 1) | Status eksekusi rule/command, koneksi online, dan error firmware |
| `POST /api/voice` | ESP32-S3 #1 -> Node-RED | HTTP POST | Upload rekaman WAV 16 kHz 16-bit mono (`Content-Type: audio/wav`, timeout >= 20000 ms) |
| `POST /api/text` | Client / Uji -> Node-RED | HTTP POST | Input teks JSON `{"text":"..."}` untuk pengujian dan kontrol alternatif |

---

## 3. Skema JSON Perintah & Whitelist Keamanan (`Node-RED -> ESP32-S3 #1`)

Node-RED memvalidasi setiap output Gemini melalui **Validator Whitelist** sebelum publish ke MQTT. Pesan ke `room/command/now` dan `room/rules/new` **selalu memiliki tepat 6 field** (field tidak terpakai bernilai `null`):

### A. Immediate Command (`room/command/now`)
```json
{
  "action": "turn_off",
  "target": "ac",
  "mode": "immediate",
  "trigger_type": null,
  "comparator": null,
  "trigger_value": null
}
```

### B. Conditional Rule (`room/rules/new`)
```json
{
  "action": "turn_off",
  "target": "lampu",
  "mode": "conditional",
  "trigger_type": "room_empty_sec",
  "comparator": ">=",
  "trigger_value": 60
}
```

### C. Aturan Whitelist & Rentang Aman

| Field | Nilai yang Diizinkan (Whitelist) | Keterangan |
| :--- | :--- | :--- |
| `action` | `"turn_on"`, `"turn_off"` | Standar aksi seluruh tim (bukan `"on"`/`"off"`) |
| `target` | `"lampu"`, `"kipas"`, `"ac"` | Standar nama perangkat seluruh tim (bukan `"lamp"`/`"fan"`) |
| `mode` | `"immediate"`, `"conditional"` | Menentukan routing topik MQTT di Node-RED |
| `trigger_type` | `null` \| `"room_empty_sec"` \| `"temp_c"` \| `"hum_pct"` | Wajib `null` jika `immediate`; wajib terisi jika `conditional` |
| `comparator` | `null` \| `">"` \| `"<"` \| `">="` \| `"<="` \| `"=="` | Operator perbandingan float di `RuleEngine` |
| `trigger_value` | `null` \| angka dalam rentang aman | `temp_c`: **15–45** (°C), `room_empty_sec`: **10–3600** (detik bulat), `hum_pct`: **0–100** (%) |

### D. Clear Rules (`room/rules/clear`) & Security Reject Alert (`room/alert/rejected`)
- `room/rules/clear`: payload string `"clear"` -> ESP32-S3 mereset seluruh `activeRules[10]`.
- `room/alert/rejected`:
  ```json
  {
    "reason": "target tidak diizinkan: pintu brankas",
    "transcript": "buka pintu brankas"
  }
  ```
  Node-RED **tidak** mem-publish ke `room/command/now` maupun `room/rules/new`, mencatat status `DITOLAK` merah di Dashboard, dan mengirim `room/alert/rejected` agar ESP32-S3 membunyikan **Buzzer peringatan**.

---

## 4. Skema Telemetri & Feedback (`ESP32-S3 #1 -> Node-RED`)

> **Kompatibilitas Ganda di Node-RED**: Function node `telemetry.js` dan `feedback.js` di Node-RED telah disinkronkan agar mendukung **kedua** format di bawah ini (baik format lengkap/ringkas maupun format eksisting firmware Orang 1). Jika tidak ada telemetri > 30 detik, Dashboard menandai ESP32 `OFFLINE`.

### A. Telemetry (`room/status/telemetry`)
- **Format Lengkap Disarankan (termasuk status aktuator)**:
  ```json
  {
    "temp": 28.5,
    "hum": 60.0,
    "pir": 1,
    "lampu": 1,
    "kipas": 0,
    "ac": 0,
    "rules": 2
  }
  ```
- **Format Firmware Orang 1 Saat Ini (tetap didukung penuh oleh Node-RED)**:
  ```json
  {
    "pir_motion": false,
    "last_motion_ms": 12000,
    "temp_c": 27.5,
    "hum_pct": 62.0,
    "is_valid": true,
    "active_rules": 2,
    "uptime_ms": 30045
  }
  ```

### B. Feedback (`room/status/feedback`)
- **Saat Rule Kondisional Tereksekusi (memicu log `RULE JALAN` + Push Notifikasi Blynk)**:
  ```json
  {"type": "rule_executed", "target": "lampu", "action": "turn_off", "detail": "room_empty_sec >= 60"}
  ```
  *(Format firmware Orang 1 `{"status": "rule_triggered", "detail": "rule_fired:lampu->turn_off", "uptime_ms": ...}` juga otomatis dikenali sebagai `RULE JALAN` dan memicu push notifikasi Blynk).*
- **Saat Perintah / Status Umum / Error**:
  ```json
  {"type": "command_executed", "target": "kipas", "action": "turn_on"}
  {"status": "ok", "detail": "command_queued", "uptime_ms": 15210}
  {"status": "error", "detail": "invalid_command_json", "uptime_ms": 15500}
  ```

---

## 5. Kontrak Endpoint HTTP (`POST /api/voice` & `POST /api/text`)

### A. `POST /api/voice` (Upload Audio WAV dari ESP32-S3 #1)
- **URL**: `http://<IP-LAPTOP>:1880/api/voice`
- **Header**: `Content-Type: audio/wav`
- **Body**: Biner WAV mentah = **44-byte RIFF/WAVE header** (`RIFF....WAVE`) + **PCM 16 kHz, 16-bit signed LE, Mono**, durasi 3–5 detik (~96–160 KB di PSRAM via `ps_malloc`). Ukuran valid: 1.000 byte s/d 4 MB.
- **Timeout HTTP Client di ESP32-S3**: Wajib diset **`>= 20000` ms (20 detik)** karena upload + inferensi multimodal Gemini + 1x retry membutuhkan 2–12 detik.
- **Respons HTTP**:
  - `200 OK`: `{"status":"ACCEPTED","transcript":"nyalakan kipas","command":{...},"topic":"room/command/now"}`
  - `422 Unprocessable Entity`: `{"status":"REJECTED","reason":"target tidak diizinkan: brankas","transcript":"buka pintu brankas"}` (opsional bunyikan Buzzer selain dari MQTT `room/alert/rejected`)
  - `400 Bad Request`: `{"status":"ERROR","reason":"Header WAV tidak valid ..."}`

### B. `POST /api/text` (Pengujian Teks & Integrasi)
- **Header**: `Content-Type: application/json`
- **Body**: `{"text": "Hai Asisten, nyalakan kipas"}` -> respons identik (`200` / `422` / `400`).

---

## 6. Kontrak Internal Firmware ESP32-S3 #1 (FreeRTOS SMP) & BLE Sensor Node #2

### A. Pembagian Core SMP (`xTaskCreatePinnedToCore`)
- **Core 0 (Network & BLE Comm)**:
  - `Task_MQTTHandler` (Prioritas 3, Stack 8192): WiFi STA, MQTT Pub/Sub, HTTP POST `/api/voice` dari `qAudioToNet`.
  - `Task_SensorComm` (Prioritas 2, Stack >= 4096): BLE Passive Scanner menerima paket `SMARTROOM_NODE`.
- **Core 1 (Audio, Rule Engine & Actuators)**:
  - `Task_WakeWord` (Prioritas 4, Stack 8192): Deteksi Wake Word `ESP-SR` / tombol Push-to-Talk -> `semWakeDetected`.
  - `Task_AudioCapture` (Prioritas 4, Stack 8192): Rekam I2S INMP441 ke PSRAM (`ps_malloc`) -> kirim `AudioBufferMsg` ke `qAudioToNet`.
  - `Task_RuleEngine` (Prioritas 3, Stack 4096): Evaluasi `activeRules[10]` tiap 5 detik (`tmrRuleEval`).
  - `Task_ActuatorControl` (Prioritas 3, Stack 4096): Eksekusi `qCmdToActuator` ke Relay, IR KY-005, dan Buzzer/LED.

### B. Structs & Primitif FreeRTOS (`include/SharedTypes.h`)
```cpp
struct SensorData {          // Catatan sinkronisasi dengan RoomSensorData (Orang 3):
    bool pirMotion;          // <- motionDetected (data.motion == 1)
    uint32_t lastMotionMs;   // <- lastMotionMillis (millis() saat pirMotion == true)
    float tempC;             // <- temperature (data.temp_x100 / 100.0f)
    float humPct;            // <- humidity (data.hum_x100 / 100.0f)
    bool isValid;            // <- sensorOnline (false jika >35s tanpa paket BLE)
};

struct ActuatorCmd {
    char target[16];         // "lampu" | "kipas" | "ac" | "buzzer"
    char action[16];         // "turn_on" | "turn_off" | "alert"
};

struct RuleItem {
    bool active;
    char target[16];
    char action[16];
    char triggerType[20];    // "room_empty_sec" | "temp_c" | "hum_pct"
    char comparator[4];      // ">" | "<" | ">=" | "<=" | "=="
    float triggerValue;
    bool triggered;
};

struct AudioBufferMsg {
    uint8_t* wavPtr;         // Dialokasikan via ps_malloc() oleh Task_AudioCapture, di-free() oleh pemanggil HTTP POST
    size_t wavLen;
};
```

| Handle | Tipe | Fungsi & Aturan Sinkronisasi |
| :--- | :--- | :--- |
| `qAudioToNet` | `QueueHandle_t` (4) | `Task_AudioCapture` -> `Task_MQTTHandler` (wajib `free(wavPtr)` usai HTTP POST) |
| `qRuleToEngine` | `QueueHandle_t` (10) | `Task_MQTTHandler` -> `Task_RuleEngine` |
| `qCmdToActuator` | `QueueHandle_t` (10) | `Task_MQTTHandler` & `Task_RuleEngine` -> `Task_ActuatorControl` |
| `mtxRules` | `SemaphoreHandle_t` | Melindungi `activeRules[10]` (timeout `pdMS_TO_TICKS(100)`) |
| `mtxSensor` | `SemaphoreHandle_t` | Melindungi `currentSensor` (timeout `pdMS_TO_TICKS(100)`) |
| `mtxActuator` | `SemaphoreHandle_t` | Melindungi state & driver aktuator (timeout `pdMS_TO_TICKS(100)`) |
| `semWakeDetected` | `SemaphoreHandle_t` (Binary) | Sinyal trigger mulai rekam dari `Task_WakeWord` ke `Task_AudioCapture` |
| `tmrRuleEval` | `TimerHandle_t` (5000 ms, reload) | Memicu evaluasi berkala `Task_RuleEngine` |
| `tmrRecStop` | `TimerHandle_t` (5000 ms, one-shot) | Batas durasi perekaman WAV |

### C. Protokol Paket BLE Advertising (`ESP32-S3 #2 -> ESP32-S3 #1`, Orang 3)
- Nama Perangkat BLE: `"SMARTROOM_NODE"`, Manufacturer ID: `0xFFFF`, Durasi Broadcast: `1500 ms`, Siklus Deep Sleep: Timer `10 detik` + Wakeup `EXT0` PIR (`GPIO 4`).
- Payload terpaket (`8 byte`, `__attribute__((packed))`):
  ```cpp
  struct __attribute__((packed)) SensorAdvPayload {
      uint16_t companyId;  // 0xFFFF
      uint8_t  nodeId;     // 1
      uint8_t  motion;     // 1 = gerakan terdeteksi, 0 = kosong
      int16_t  temp_x100;  // Suhu * 100 (mis. 2750 = 27.50 C)
      uint16_t hum_x100;   // Kelembapan * 100 (mis. 6200 = 62.00 %)
  };
  ```

---

## 7. Daftar Pinout Hardware

> **Peringatan ESP32-S3 N16R8 (Octal PSRAM):**
> Dilarang menggunakan **GPIO 26–37** (SPI Flash & Octal PSRAM), **GPIO 19–20** (Native USB D-/D+), dan **GPIO 43–44** (UART0 Serial).

### A. Main Hub — ESP32-S3 #1 (Orang 1 & Orang 2)

| Modul / Komponen | Fungsi | Pin ESP32-S3 #1 | Keterangan Rangkaian |
| :--- | :--- | :---: | :--- |
| I2S Mic (INMP441) | `I2S_SCK` (BCLK) | `GPIO 4` | `VDD` -> `3V3`, `GND` -> `GND`, **`L/R` -> `GND`** (Mono Left) |
| I2S Mic (INMP441) | `I2S_WS` (LRCLK) | `GPIO 5` | Word Select 16 kHz |
| I2S Mic (INMP441) | `I2S_SD` (DOUT) | `GPIO 6` | Data serial audio masuk |
| Relay Channel 1 | Aktuator `lampu` | `GPIO 10` | `RELAY_ACTIVE_LOW = 1` di `Config.h` (ubah ke `0` bila Active-HIGH) |
| Relay Channel 2 | Aktuator `kipas` | `GPIO 11` | `RELAY_ACTIVE_LOW = 1` di `Config.h` |
| IR Transmitter (KY-005) | Aktuator `ac` | `GPIO 12` | Via resistor `100–220 Ohm` ke Base NPN `2N2222` (VCC IR ke `5V`) |
| Buzzer Peringatan | Alert S4 & Beep Status | `GPIO 13` | `BUZZER_IS_PASSIVE = 0` (ubah ke `1` bila memakai passive buzzer KY-006) |
| Tombol Push-to-Talk | Trigger Rekam Suara | `GPIO 14` | `INPUT_PULLUP` internal aktif — sambung kaki tombol ke `GPIO 14` & `GND` |
| IR Receiver (KY-022) | Kalibrasi Remote AC | `GPIO 15` | Dipakai saat mode `[env:ir-capture]` untuk merekam sinyal remote asli |
| Status RGB LED | Indikator Rekam/Status | `GPIO 48` | Onboard WS2812 RGB (Biru = Rekam, Hijau = Diterima, Merah = Ditolak) |
| Komunikasi Sensor Node | BLE Passive Scan | Radio BLE | Menerima paket `SMARTROOM_NODE` (`0xFFFF`) tanpa kabel UART |

### B. Sensor Node — ESP32-S3 #2 (Orang 3)

| Modul | Fungsi | GPIO | Catatan |
| :--- | :--- | :--- | :--- |
| PIR HC-SR501 | `PIR_OUT` (EXT0 Wakeup) | `GPIO 4` | Wajib RTC GPIO (0–21); VCC ke 5V/VBUS, Time Delay minimum |
| Sensor Suhu & Lembap | `DHT22_DATA` | `GPIO 6` | VCC ke 3V3, resistor pull-up 10 kOhm ke 3V3 bila modul 4-pin |
