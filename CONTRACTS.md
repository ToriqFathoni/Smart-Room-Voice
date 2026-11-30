# Smart Room Voice & NLP Control — Interface Contracts (ESP32-S3 Node)

Dokumen ini menjadi kontrak antarmuka antara:
- **Orang 1**: Lead Firmware & FreeRTOS Architect (`main.cpp`, `MQTTHandler`, `RuleEngine`, `SharedTypes.h`)
- **Orang 2**: Audio Pipeline & Actuator Driver (`AudioPipeline`, `ActuatorDriver`)
- **Orang 3**: Sensor Node & Comm (`SensorComm`)
- **Orang 4**: Backend / Node-RED / STT-NLP / MQTT Broker

---

## 1. Daftar Topik MQTT & Endpoint HTTP

| Arah | Protokol | Topik / Endpoint | Deskripsi |
| :--- | :--- | :--- | :--- |
| Backend -> ESP32-S3 | MQTT (Sub) | `room/command/now` | Perintah aktuator langsung (*immediate*) |
| Backend -> ESP32-S3 | MQTT (Sub) | `room/rules/new` | Menambahkan rule otomasi (*conditional*) |
| Backend -> ESP32-S3 | MQTT (Sub) | `room/rules/clear` | Menghapus seluruh rule aktif (`activeRules[10]`) |
| ESP32-S3 -> Backend | MQTT (Pub) | `room/status/telemetry` | Data sensor periodik (tiap 10 detik) |
| ESP32-S3 -> Backend | MQTT (Pub) | `room/status/feedback` | Status eksekusi, error JSON/queue, & koneksi |
| ESP32-S3 -> Node-RED | HTTP POST | `NODE_RED_VOICE_URL` | Upload audio WAV (`Content-Type: audio/wav`) |

---

## 2. Skema JSON

### A. Immediate Command (`room/command/now`)
```json
{
  "target": "lamp",
  "action": "on"
}
```
- `target` (string, maks 15 karakter): mis. `"lamp"`, `"fan"`, `"ac"`
- `action` (string, maks 15 karakter): mis. `"on"`, `"off"`, `"toggle"`

### B. Conditional Rule (`room/rules/new`)
```json
{
  "target": "fan",
  "action": "on",
  "trigger_type": "temp_c",
  "comparator": ">=",
  "trigger_value": 28.0
}
```
- `trigger_type` (string, maks 19 karakter):
  - `"room_empty_sec"` — durasi tidak ada gerakan PIR dalam detik (`(millis() - lastMotionMs) / 1000.0`)
  - `"temp_c"` — suhu ruangan dalam °C
  - `"hum_pct"` — kelembapan relatif dalam %
- `comparator` (string, maks 3 karakter): `">"`, `">="`, `"<"`, `"<="`, `"=="`
- `trigger_value` (float): nilai ambang batas (*threshold*)

### C. Clear Rules (`room/rules/clear`)
Payload bebas (mis. `"{}"` atau `"clear"`). Mengosongkan seluruh slot `activeRules[10]`.

### D. Telemetry (`room/status/telemetry`)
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

### E. Feedback (`room/status/feedback`)
```json
{
  "status": "ok",
  "detail": "command_queued",
  "uptime_ms": 15210
}
```

---

## 3. Kontrak Struct & Primitif FreeRTOS (`include/SharedTypes.h`)

### Structs

```cpp
struct SensorData {
    bool pirMotion;
    uint32_t lastMotionMs;
    float tempC;
    float humPct;
    bool isValid;
};

struct ActuatorCmd {
    char target[16];
    char action[16];
};

struct RuleItem {
    bool active;
    char target[16];
    char action[16];
    char triggerType[20];
    char comparator[4];
    float triggerValue;
    bool triggered;
};

struct AudioBufferMsg {
    uint8_t* wavPtr;
    size_t wavLen;
};
```

### Queues, Mutexes, Semaphore, Timers, & Globals

| Handle / Variabel | Tipe | Kepemilikan & Aturan Pakai |
| :--- | :--- | :--- |
| `qAudioToNet` | `QueueHandle_t` (cap: 4) | Producer: `Task_AudioCapture` (alokasi buffer WAV di PSRAM via `ps_malloc`), Consumer: `Task_MQTTHandler` (wajib `free(wavPtr)` setelah HTTP POST) |
| `qRuleToEngine` | `QueueHandle_t` (cap: 10) | Producer: `Task_MQTTHandler`, Consumer: `Task_RuleEngine` |
| `qCmdToActuator` | `QueueHandle_t` (cap: 10) | Producer: `Task_MQTTHandler` & `Task_RuleEngine`, Consumer: `Task_ActuatorControl` |
| `mtxRules` | `SemaphoreHandle_t` | Melindungi `activeRules[10]` (timeout standar `pdMS_TO_TICKS(100)`) |
| `mtxSensor` | `SemaphoreHandle_t` | Melindungi `currentSensor` (timeout standar `pdMS_TO_TICKS(100)`) |
| `mtxActuator` | `SemaphoreHandle_t` | Melindungi operasi driver aktuator di `Task_ActuatorControl` |
| `semWakeDetected` | `SemaphoreHandle_t` (Binary) | Trigger dari `Task_WakeWord` ke `Task_AudioCapture` |
| `tmrRuleEval` | `TimerHandle_t` (5000 ms, auto-reload) | Memicu evaluasi berkala di `Task_RuleEngine` |
| `tmrRecStop` | `TimerHandle_t` (5000 ms, one-shot) | Batas durasi rekam suara di `AudioPipeline` |

### Pembagian Core SMP
- **Core 0** (Network & Sensor Comm): `Task_MQTTHandler` (prio 3), `Task_SensorComm` (prio 2)
- **Core 1** (Audio, Rules & Actuators): `Task_WakeWord` (prio 4), `Task_AudioCapture` (prio 4), `Task_RuleEngine` (prio 3), `Task_ActuatorControl` (prio 3)

---

## 4. Daftar Pinout Sementara (ESP32-S3-DevKitC-1 N16R8)

> **Peringatan Hardware N16R8 (Octal PSRAM):**
> Jangan gunakan **GPIO 26–37** (dipakai SPI Flash & Octal PSRAM), **GPIO 19–20** (USB D-/D+), dan **GPIO 43–44** (UART0 Serial Monitor).

| Modul | Fungsi | GPIO Sementara | Pemilik |
| :--- | :--- | :--- | :--- |
| I2S Mic (INMP441) | `I2S_SCK` (BCLK) | `GPIO 4` | Orang 2 |
| I2S Mic (INMP441) | `I2S_WS` (LRCLK) | `GPIO 5` | Orang 2 |
| I2S Mic (INMP441) | `I2S_SD` (DOUT) | `GPIO 6` | Orang 2 |
| Relay / Aktuator 1 | `lamp` | `GPIO 10` | Orang 2 |
| Relay / Aktuator 2 | `fan` | `GPIO 11` | Orang 2 |
| Relay / Aktuator 3 | `ac` (IR / Relay) | `GPIO 12` | Orang 2 |
| Comm Sensor Node | `UART2_RX` | `GPIO 17` | Orang 3 |
| Comm Sensor Node | `UART2_TX` | `GPIO 18` | Orang 3 |
| Status Indicator | Onboard RGB LED / LED | `GPIO 48` | Orang 1 / 2 |
