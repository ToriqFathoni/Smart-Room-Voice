# Final Project IoT 2026: Smart Room Voice & NLP Control

- Tenggat Pengumpulan: 6 Desember 2026 | Presentasi: 7–12 Desember 2026 | Tim: 4 Orang

## 1. Ringkasan & Arsitektur End-to-End
Sistem otomatisasi ruangan berbasis perintah suara natural yang diterjemahkan Gemini Flash Multimodal (STT + NLP sekaligus) menjadi aturan JSON terstruktur, divalidasi di Node-RED, dikirim via MQTT Broker (Mosquitto lokal) ke ESP32-S3, lalu dieksekusi ke Relay 2-Channel (lampu/kipas) dan IR Transmitter KY-005 (AC).

Alur Data:
`[Mic I2S INMP441] -> [ESP32-S3 Core 1: Wake Word ESP-SR / Push-to-Talk -> Rekam WAV 3-5s di PSRAM] -> (HTTP POST /api/voice) -> [Node-RED Lokal] <-> [Gemini Flash API] -> [Validator Whitelist] -> (MQTT Broker: room/command/now | room/rules/new | room/alert/rejected) -> [ESP32-S3 Core 0: Task_MQTTHandler] -> [Queue] -> [Core 1: Task_RuleEngine + Software Timer 5s + Mutex] <-> [Node Sensor ESP32-S3 #2: PIR + DHT22 + Deep Sleep via BLE] -> [Task_ActuatorControl: Relay, IR KY-005, Buzzer/LED] -> (MQTT room/status/telemetry & feedback) -> [FlowFuse Dashboard 2.0 + Blynk]`

## 2. Cakupan 10 Modul Praktikum
1. SMP: Pin task eksplisit Core 0 (WiFi, HTTP, MQTT, BLE) vs Core 1 (Wake Word, Audio, Rule Engine, Aktuator) via `xTaskCreatePinnedToCore()`.
2. Task Management: 6 task FreeRTOS bertingkat (`Task_WakeWord` P4, `Task_AudioCapture` P4, `Task_MQTTHandler` P3, `Task_RuleEngine` P3, `Task_ActuatorControl` P3, `Task_SensorComm` P2).
3. Memory & Queue: `qAudioToNet`, `qRuleToEngine`, `qCmdToActuator` + buffer WAV di PSRAM (`ps_malloc`).
4. Deadlock & Synchronization: Mutex `mtxRules`, `mtxSensor`, `mtxActuator` dengan timeout (`pdMS_TO_TICKS(100)`) + Binary Semaphore `semWakeDetected`.
5. Software Timer: `tmrRuleEval` (5 detik) dan `tmrRecStop` (3–5 detik).
6. Bluetooth & BLE: BLE Advertising dari Node Sensor ESP32-S3 #2 ke ESP32-S3 #1.
7. MQTT, HTTP, WiFi: WiFi STA, HTTP POST `/api/voice` & Gemini API, MQTT Pub/Sub (`PubSubClient`).
8. Power Management: Deep Sleep pada Node Sensor (Timer 10s + EXT0 wakeup PIR).
9. IoT Platform: Node-RED FlowFuse Dashboard 2.0 (`@flowfuse/node-red-dashboard`) + Blynk (push notifikasi & fallback).
10. MESH (Opsional): Dapat ditambah ESP32 #3 via `painlessMesh` jika ingin 10/10 modul (9/10 sudah melampaui syarat minimal 6 modul).

## 3. Kontrak JSON & Keamanan Whitelist
- Immediate: `{"action":"turn_off","target":"ac","mode":"immediate","trigger_type":null,"comparator":null,"trigger_value":null}`
- Conditional: `{"action":"turn_off","target":"lampu","mode":"conditional","trigger_type":"room_empty_sec","comparator":">=","trigger_value":60}`
- Whitelist: `action` in `["turn_on","turn_off"]`, `target` in `["lampu","kipas","ac"]`, `mode` in `["immediate","conditional"]`, `trigger_type` in `["room_empty_sec","temp_c","hum_pct"]`, `comparator` in `[">","<",">=","<=","=="]`, rentang aman `temp_c` 15–45, `room_empty_sec` 10–3600, `hum_pct` 0–100.
- Jika melanggar whitelist: tolak (REJECTED), jangan publish command/rule, tampilkan log merah di Dashboard, kirim sinyal ke `room/alert/rejected` agar Buzzer berbunyi.

## 4. Pembagian Tugas Tim
- Orang 1 (Lead Firmware & FreeRTOS Architect): Kerangka dual-core ESP32-S3, Queue/Mutex/Timer, `Task_MQTTHandler`, `Task_RuleEngine`, integrasi akhir firmware.
- Orang 2 (Audio Pipeline, Wake Word & Actuator Specialist): IR Capture KY-022 & Replay KY-005 + NPN 2N2222, `ActuatorDriver.h` (Relay, IR, Buzzer/LED), `AudioPipeline.h` (INMP441 WAV 16kHz mono di PSRAM, HTTP POST `/api/voice`, `ESP-SR` + Push-to-Talk).
- Orang 3 (Sensor Node, Connectivity & Power Specialist): ESP32-S3 #2 (PIR HC-SR501 + DHT22 + Deep Sleep + BLE Advertising), `SensorComm.h` untuk Orang 1, kerapian wiring & casing.
- Orang 4 (Cloud AI Orchestrator, Blynk & Docs Lead): Mosquitto Broker, Node-RED (`flows.json`, Gemini Multimodal + 1x retry, Whitelist Validator), FlowFuse Dashboard 2.0, Blynk, GitHub & laporan akhir.

## 5. 4 Skenario Wajib Presentasi
- S1 (Immediate): "Hai Nama, nyalakan kipas" -> Relay aktif < 3 detik, Dashboard & Blynk update.
- S2 (Conditional + Sensor + Power): "Hai Nama, kalau ruangan kosong 1 menit, matikan lampu" -> PIR kosong 1 menit -> lampu mati otomatis + push notifikasi Blynk.
- S3 (IR Control AC): "Hai Nama, matikan AC" -> KY-005 kirim sinyal IR ke AC / kipas demo.
- S4 (Security Validation): "Buka pintu brankas" / "Set suhu ke 500 derajat" -> DITOLAK Node-RED, tanpa publish command/rule, log REJECTED merah, `room/alert/rejected` bunyikan Buzzer.
