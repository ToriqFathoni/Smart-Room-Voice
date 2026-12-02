# Smart Room Voice & NLP Control — Final Project IoT 2026

Sistem otomatisasi ruangan berbasis perintah suara Bahasa Indonesia natural menggunakan **ESP32-S3 Dual-Core (FreeRTOS SMP)**, **Node Sensor BLE Hemat Daya (Deep Sleep)**, **Gemini Multimodal API (STT + NLP)**, **Node-RED Whitelist Validator**, **Mosquitto MQTT**, **FlowFuse Dashboard 2.0**, dan **Blynk**.

---

## 1. Arsitektur Sistem End-to-End

```text
[Mic I2S INMP441]
   -> [ESP32-S3 #1 Core 1: Wake Word ESP-SR / Push-to-Talk -> Rekam WAV 16kHz di PSRAM]
   -> (HTTP POST /api/voice)
   -> [Node-RED Lokal] <-> [Gemini Multimodal API + Retry 1x]
   -> [Validator Skema & Whitelist Keamanan]
        |-- Valid   -> (MQTT: room/command/now | room/rules/new)
        |-- Ditolak -> (MQTT: room/alert/rejected -> Buzzer Peringatan)
   -> [ESP32-S3 #1 Core 0: Task_MQTTHandler] -> [FreeRTOS Queue]
   -> [ESP32-S3 #1 Core 1: Task_RuleEngine (Timer 5s + Mutex)]
        <-> (BLE Advertising) <-> [ESP32-S3 #2 Sensor Node: PIR + DHT22 + Deep Sleep 10s/EXT0]
   -> [Task_ActuatorControl: Relay 2-Ch (Lampu, Kipas), IR KY-005 (AC), Buzzer/LED]
   -> (MQTT: room/status/telemetry & room/status/feedback)
   -> [FlowFuse Dashboard 2.0 + Blynk Push Notification]
```

Sistem ini mencakup **9 dari 10 Modul Praktikum IoT** (SMP Dual-Core, FreeRTOS Task Management, Queue & PSRAM, Mutex & Binary Semaphore, Software Timer, BLE Advertising, WiFi/HTTP/MQTT, Deep Sleep Power Management, serta IoT Platform Dashboard 2.0 + Blynk).

---

## 2. Struktur Folder Repositori

```text
Smart-Room-Voice/
├── include/                      # Header firmware ESP32-S3 #1 (Config.example.h, SharedTypes, dll.)
├── src/                          # Firmware lengkap ESP32-S3 #1 (SMP, MQTT, RuleEngine, I2S WAV, Relay/IR/Buzzer, BLE Scan)
├── sensor-node/src/main.cpp      # Firmware lengkap ESP32-S3 #2 (PIR + DHT22 + BLE Broadcast + Deep Sleep 10s/EXT0)
├── ir-capture/src/main.cpp       # Utilitas kalibrasi perekam sinyal remote AC asli (KY-022 di GPIO 15)
├── smart-room-nodered/           # Cloud AI Orchestrator: Node-RED flow, UI 3-kolom modern, validator, & suite uji
│   ├── functions/                # Logika modular tiap Function Node (validator, Gemini, telemetri, Blynk)
│   ├── tools/build_flows.js      # Generator otomatis flows.json dari functions/*.js + prompt
│   ├── tests/                    # Unit test, broker MQTT dev (Aedes), mock Gemini, & E2E smoke test
│   ├── flows.json                # Flow Node-RED siap pakai (65 node + FlowFuse Dashboard 2.0)
│   ├── gemini_system_prompt.txt  # System prompt ekstraksi perintah suara/teks ke JSON
│   ├── mosquitto.conf            # Konfigurasi broker MQTT lokal (port 1883)
│   └── start.ps1 / start.sh      # Skrip peluncur Node-RED dengan variabel .env
├── docs/                         # Dokumentasi tim & spesifikasi perangkat keras
│   ├── BLUEPRINT.md              # Blueprint lengkap proyek, modul praktikum, & skenario presentasi
│   └── SPECS_ORANG2_DAN_ORANG3.md# Spesifikasi audio/aktuator (Orang 2) & kode final BLE/Deep Sleep (Orang 3)
├── CONTRACTS.md                  # Kontrak antarmuka tunggal (MQTT, JSON 6-field, HTTP, Struct, Pinout)
└── platformio.ini                # Konfigurasi build PlatformIO untuk ESP32-S3-DevKitC-1 (Octal PSRAM)
```

---

## 3. Pembagian Tugas Tim (4 Orang)

| Anggota | Peran | Cakupan Komponen |
| :--- | :--- | :--- |
| **Orang 1** | Lead Firmware & FreeRTOS Architect | Kerangka SMP Dual-Core ESP32-S3 #1, Queue/Mutex/Timer, `Task_MQTTHandler`, `Task_RuleEngine`, integrasi firmware |
| **Orang 2** | Audio Pipeline, Wake Word & Actuator Specialist | Mic I2S INMP441 (WAV PSRAM), `ESP-SR` / Push-to-Talk, HTTP POST `/api/voice`, Relay 2-Ch, IR KY-022/KY-005 + 2N2222, Buzzer |
| **Orang 3** | Sensor Node, Connectivity & Power Specialist | Node Sensor ESP32-S3 #2 (PIR HC-SR501 + DHT22 + Deep Sleep Timer/EXT0 + BLE Broadcast) & `SensorComm` BLE Scanner |
| **Orang 4** | Cloud AI Orchestrator, Blynk & Docs Lead | Mosquitto Broker, Node-RED (`flows.json`, Gemini Multimodal + Retry 1x, Whitelist Validator), FlowFuse Dashboard 2.0, Blynk, & Dokumentasi |

---

## 4. Empat Skenario Wajib Presentasi & Demo

1. **S1 — Immediate Voice Control**: *"Hai Nama, nyalakan kipas"* -> Node-RED memvalidasi & mem-publish ke `room/command/now` -> Relay kipas menyala (< 3 detik), Dashboard & Blynk terbarui.
2. **S2 — Conditional Rule + Sensor BLE + Power**: *"Hai Nama, kalau ruangan kosong 1 menit, matikan lampu"* -> tersimpan via `room/rules/new` (`room_empty_sec >= 60`) -> saat PIR tidak mendeteksi gerakan selama 60 detik, lampu mati otomatis + feedback memicu **push notifikasi Blynk**.
3. **S3 — Kontrol IR AC**: *"Hai Nama, matikan AC"* -> `room/command/now` (`target: "ac"`, `action: "turn_off"`) -> pemancar IR KY-005 mengirim sinyal inframerah ke perangkat.
4. **S4 — Validasi Keamanan (Security Whitelist)**: *"Buka pintu brankas"* / *"Set suhu AC ke 500 derajat"* -> **DITOLAK** oleh Validator Node-RED (`HTTP 422`), tidak ada perintah/rule dikirim ke MQTT, log merah `DITOLAK` tampil di Dashboard, dan sinyal `room/alert/rejected` membunyikan **Buzzer peringatan**.

---

## 5. Panduan Cepat Menjalankan Backend & Dashboard (Tanpa Hardware)

1. Isi `GEMINI_API_KEY` dari Google AI Studio pada `smart-room-nodered/.env`.
2. Jalankan MQTT Broker (Mosquitto lokal atau broker bawaan `node tests/dev_broker.js`) dan Node-RED (`.\start.ps1` di dalam `smart-room-nodered/`).
3. Buka Dashboard di **`http://localhost:1880/dashboard`**.

Panduan instalasi lengkap, pengujian unit/smoke test, simulasi tanpa API key, serta integrasi Blynk tersedia di dokumentasi berikut:

- **Kontrak Antarmuka Tim**: [CONTRACTS.md](CONTRACTS.md)
- **Blueprint Proyek**: [docs/BLUEPRINT.md](docs/BLUEPRINT.md)
- **Spesifikasi & Kode Orang 2 & 3**: [docs/SPECS_ORANG2_DAN_ORANG3.md](docs/SPECS_ORANG2_DAN_ORANG3.md)
- **Panduan Node-RED, Gemini, & Pengujian (Orang 4)**: [smart-room-nodered/README.md](smart-room-nodered/README.md)
