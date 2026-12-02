# Smart Room: Node-RED + Gemini (Bagian Orang 4)

Paket ini berisi seluruh sisi **Cloud AI Orchestrator**: flow Node-RED siap import, dashboard FlowFuse 2.0, validator keamanan, integrasi Gemini (teks + audio), Blynk, dan alat uji. Semuanya bisa dijalankan dan dites **tanpa hardware ESP32**.

```
Teks dashboard / HTTP /api/text / Blynk / tombol          Audio WAV (ESP32) POST /api/voice
                      \                                      /
                       v                                    v
                 [Build Gemini Request] -> [Gemini API] -> [Parse + retry 1x]
                                                     |
                                      [Validator Skema & Whitelist]
                                        |                   |
                                     lolos               ditolak
                                        |                   |
              MQTT room/command/now | room/rules/new     MQTT room/alert/rejected (buzzer)
                                        |                   |
                    Dashboard log + notifikasi + balasan HTTP (200 / 422)
```

## Isi paket

| File | Fungsi |
| :--- | :--- |
| `flows.json` | Flow Node-RED + Dashboard 2.0 Modern UI (Vue 3 / Vuetify 3). **Otomatis dimuat `start.ps1`.** |
| `gemini_system_prompt.txt` | System prompt Gemini (sumber untuk build flow) |
| `CONTRACTS.md` | Referensi ke kontrak antarmuka terpadu di `../CONTRACTS.md` |
| `mosquitto.conf` | Konfigurasi broker lokal (port 1883, LAN) |
| `.env.example` | Contoh variabel lingkungan (API key, model, Blynk) |
| `start.ps1` / `start.sh` | Muat `.env` lalu jalankan Node-RED langsung dengan `flows.json` |
| `functions/*.js` | Kode tiap function node (validator, Gemini, telemetri, `ui_sync`, `ui_router`, dll.) |
| `templates/*` | Antarmuka 3-kolom seamless (`smart_room_app.vue`, `page_style.css`) |
| `tools/build_flows.js` | Membangun ulang `flows.json` dari `functions/` + `templates/` + prompt |
| `tests/` | Mock Gemini, broker dev, unit test, smoke test end-to-end, pembuat WAV uji |

---

## 1. Instalasi (sekali saja)

1. **Node.js LTS** (https://nodejs.org). Cek: `node -v`
2. **Node-RED**: `npm install -g --unsafe-perm node-red`
3. **Dashboard 2.0**: jalankan `node-red` sekali, buka http://localhost:1880, menu (kanan atas) -> *Manage palette* -> *Install* -> cari `@flowfuse/node-red-dashboard` -> Install.
   Atau lewat terminal: `cd ~/.node-red` (Windows: `cd %USERPROFILE%\.node-red`) lalu `npm install @flowfuse/node-red-dashboard`, kemudian restart Node-RED.
4. **Mosquitto** (https://mosquitto.org/download). Windows: pakai installer. Linux: `sudo apt install mosquitto mosquitto-clients`.
   *Belum bisa install Mosquitto?* Pakai broker mini bawaan paket ini (bagian 6.1).
5. **API key Gemini**: buka https://aistudio.google.com -> *Get API key*. Simpan, jangan dibagikan atau di-commit.

## 2. Konfigurasi `.env`

```
cp .env.example .env            # Windows PowerShell: Copy-Item .env.example .env
```
Isi minimal `GEMINI_API_KEY`. Model bawaan: `gemini-3.5-flash-lite` (murah, cepat, bisa input audio). Kalau hasil kurang akurat untuk audio berisik, coba `GEMINI_MODEL=gemini-3.8-flash`. Cek nama model terbaru di dokumentasi Gemini API, karena model lama bisa dipensiunkan.

## 3. Menjalankan

Gunakan **3 terminal**:

| Terminal | Perintah |
| :--- | :--- |
| 1. Broker | `mosquitto -c mosquitto.conf -v` (Windows: `& "C:\Program Files\mosquitto\mosquitto.exe" -c mosquitto.conf -v`) |
| 2. Node-RED | Windows: `.\start.ps1` · Linux/Mac: `./start.sh` |
| 3. Tes | lihat bagian 6 |

Kalau PowerShell menolak menjalankan `start.ps1`: `Set-ExecutionPolicy -Scope Process Bypass` lalu ulangi.

**Windows Firewall** (supaya ESP32 bisa menjangkau laptop), PowerShell sebagai Administrator:
```
netsh advfirewall firewall add rule name="SmartRoom" dir=in action=allow protocol=TCP localport=1880,1883
```
Catat IP laptop (`ipconfig`, cari IPv4 di adapter Wi-Fi/hotspot) dan isi ke `CONTRACTS.md`. **IP berubah kalau ganti hotspot**, jadi cek ulang sebelum demo.

## 4. Import flow

1. Buka http://localhost:1880 -> menu -> *Import* -> *select a file to import* -> pilih `flows.json` -> **Import**.
2. Klik **Deploy**. Di bawah node `MQTT Out` dan `mqtt in` harus muncul titik hijau **connected**. Kalau merah, broker belum jalan atau host salah (bagian 8).
3. Dashboard: http://localhost:1880/dashboard

Kalau broker bukan di laptop yang sama: klik dua kali node MQTT mana saja -> ikon pensil di *Server* -> ganti **Server** (mis. IP Raspberry Pi) dan, bila perlu, isi *Security* (username/password).

## 5. Fitur yang ada di flow

| Fitur | Keterangan |
| :--- | :--- |
| Input teks dashboard | Kolom "Ketik perintah", tekan Enter |
| `POST /api/text` | Body JSON `{"text":"..."}` |
| `POST /api/voice` | Body WAV mentah (dari ESP32) -> Gemini multimodal (STT + NLP sekaligus) |
| Retry otomatis | Output Gemini rusak / HTTP 5xx / 429 -> coba ulang **1x**. Jaringan mati -> ditolak dengan alasan jelas |
| Validator | Whitelist `action`, `target`, `mode`, `trigger_type`, `comparator` + rentang aman; field asing dibuang |
| Tombol manual | Lampu/Kipas/AC ON/OFF + Clear Rules. **Tetap lewat Validator** |
| Log dashboard | Riwayat 25 perintah, transkripsi, hasil/JSON, status, toast notifikasi |
| Sensor & status | Gauge suhu & kelembapan, PIR, status aktuator, jumlah rule, ESP32 online/offline |
| Rule aktif | **Salinan** rule yang dipublish Node-RED (rule asli ada di ESP32; hilang di dashboard kalau Node-RED restart) |
| Blynk | Push notifikasi saat `rule_executed` + kontrol cadangan (bagian 7). Mati otomatis kalau `BLYNK_TOKEN` kosong |

## 6. Tes bertahap (tanpa hardware)

Urutan: A (unit test, tanpa apa pun) -> B (tanpa API key) -> C (Gemini asli).

### A. Unit test (tidak butuh Node-RED / broker)
```
node tests/test_validator.js     # 28 kasus validator & keamanan
node tests/test_functions.js     # telemetri, feedback, Blynk, parser Gemini, dll.
```

### B. Tes end-to-end tanpa API key (mock Gemini + broker dev)
Mock Gemini = server palsu dengan aturan kata kunci sederhana. **Bukan** pengganti Gemini asli, hanya untuk memastikan jalur Node-RED -> MQTT benar.

```
cd tests && npm install
node dev_broker.js        # terminal A (lewati jika sudah menjalankan Mosquitto)
node mock_gemini.js       # terminal B
```
Di `.env` pakai: `GEMINI_API_KEY=dummy` dan `GEMINI_BASE_URL=http://localhost:8089`, lalu jalankan Node-RED (terminal C), import flow, Deploy. Setelah itu:
```
node e2e_smoke.js         # terminal D, harapan: "14 lolos, 0 gagal"
```
Smoke test berperan sebagai ESP32 palsu: subscribe `room/#`, lalu menembak 4 skenario wajib (immediate, conditional, AC, 2 perintah ilegal) + upload WAV + kasus error, dan mengecek MQTT yang keluar.

### C. Tes dengan Gemini asli
Hapus `GEMINI_BASE_URL` dari `.env`, isi API key asli, restart Node-RED.

**Teks via dashboard**: buka `/dashboard`, ketik lalu Enter:
- `nyalakan kipas` -> toast hijau, topik `room/command/now`
- `kalau ruangan kosong 1 menit matikan lampu` -> topik `room/rules/new`, muncul di tabel Rule Aktif
- `buka pintu brankas` -> toast merah **DITOLAK**, topik `room/alert/rejected`

**Lihat apa yang keluar ke "ESP32"** (terminal baru):
```
mosquitto_sub -h localhost -t "room/#" -v
```

**Teks via HTTP** (Windows: pakai `curl.exe`, bukan `curl`):
```
curl -X POST http://localhost:1880/api/text -H "Content-Type: application/json" -d "{\"text\":\"matikan AC\"}"
```
(Di PowerShell lebih mudah: `curl.exe -X POST http://localhost:1880/api/text -H "Content-Type: application/json" -d '{\"text\":\"matikan AC\"}'`)

**Audio via HTTP**: rekam suara dari HP/laptop ("nyalakan kipas"), ubah ke **WAV 16 kHz mono 16-bit** (mis. Audacity), lalu:
```
curl -X POST http://localhost:1880/api/voice -H "Content-Type: audio/wav" --data-binary @perintah.wav
```
`python tests/make_test_wav.py` membuat WAV berisi nada 440 Hz hanya untuk tes format (Gemini asli akan menolak karena bukan suara). Berguna dengan mock.

**Simulasi telemetri & feedback ESP32** (dashboard harus berubah):
```
mosquitto_pub -h localhost -t room/status/telemetry -m "{\"temp\":29.5,\"hum\":62,\"pir\":1,\"lampu\":1,\"kipas\":0,\"ac\":0,\"rules\":1}"
mosquitto_pub -h localhost -t room/status/feedback -m "{\"type\":\"rule_executed\",\"target\":\"lampu\",\"action\":\"turn_off\",\"detail\":\"room_empty_sec >= 60\"}"
```
Di PowerShell, kutip ganda di dalam JSON bisa bermasalah. Pakai tanda kutip tunggal di luar: `-m '{"temp":29.5,"hum":62,"pir":1}'`.

## 7. Blynk (opsional, kerjakan terakhir)

1. Buat akun di https://blynk.cloud -> **Templates** -> *New Template* (Hardware: ESP32, Connection: WiFi).
2. **Datastreams** (Virtual Pin): `V0` Integer 0-1 (lampu), `V1` Integer 0-1 (kipas), `V2` Integer 0-1 (ac), `V3` String (input teks).
3. **Events**: buat event dengan **Event Code `rule_triggered`**, aktifkan *Notify* (push notification).
4. **Web Dashboard / Mobile**: tambahkan 3 widget Switch (V0-V2) dan 1 Text Input (V3).
5. Buat **Device** dari template -> salin **Auth Token** -> isi `BLYNK_TOKEN` di `.env` -> restart Node-RED. Kalau region bukan default, isi `BLYNK_HOST` (mis. `sgp1.blynk.cloud`).
6. Tes: ubah switch V0 di Blynk -> dalam ±3 detik muncul perintah lampu di dashboard & MQTT. Ketik teks di V3 -> diproses Gemini. Publish feedback `rule_executed` (perintah di atas) -> notifikasi masuk ke HP.

Cara kerja kontrol Blynk: Node-RED **polling** tiap 3 detik (`blynk.cloud/external/api/get`). Polling pertama hanya merekam kondisi awal supaya tidak ada perintah tak sengaja saat Node-RED start. Pastikan keempat datastream V0-V3 ada, kalau tidak Blynk membalas error dan status node `Blynk Handle` merah.

## 8. Troubleshooting

| Gejala | Penyebab / solusi |
| :--- | :--- |
| Node MQTT merah "disconnected" | Broker belum jalan, atau host salah. Cek `mosquitto -v` / ganti Server di node MQTT |
| Node `ui-*` merah / "unknown type" | Dashboard 2.0 belum terpasang (bagian 1.3), restart Node-RED |
| Ditolak: `GEMINI_API_KEY belum di-set` | Node-RED tidak dijalankan lewat `start.ps1`/`start.sh`, atau `.env` kosong |
| Ditolak: `Gemini HTTP 400/403` | API key salah / model tidak tersedia untuk key-mu. Cek `GEMINI_MODEL` |
| Ditolak: `Gemini HTTP 429` | Kuota gratis habis / terlalu sering. Tunggu, atau pakai model lebih ringan |
| Ditolak: `Tidak bisa menghubungi Gemini` | Tidak ada internet / DNS. Cek hotspot |
| Teks ditolak padahal benar | Lihat kolom detail di dashboard (JSON mentah Gemini). Perbaiki `gemini_system_prompt.txt`, build ulang |
| ESP32 tidak bisa POST ke laptop | Firewall belum dibuka, IP laptop berubah, atau beda jaringan Wi-Fi |
| Audio 400 "Header WAV tidak valid" | ESP32 belum menaruh header 44 byte, atau mengirim PCM mentah |
| Dashboard kosong setelah restart | Normal: riwayat disimpan di memori Node-RED, hilang saat restart |
| Browser tidak menampilkan perubahan | Refresh halaman dashboard (Ctrl+F5) setelah Deploy ulang |

## 9. Mengedit logika & prompt

Edit `functions/*.js` atau `gemini_system_prompt.txt`, lalu:
```
node tools/build_flows.js
```
Import `flows.json` baru di Node-RED (pilih *Replace* / hapus tab lama), Deploy. Jalankan lagi unit test.

## 10. Info untuk anggota tim lain

**Orang 1 (MQTT / RuleEngine)**: subscribe `room/command/now`, `room/rules/new`, `room/rules/clear`, `room/alert/rejected`; publish `room/status/telemetry` & `room/status/feedback`. Untuk `PubSubClient` panggil `setBufferSize(512)` (bawaan 256 byte). Detail di `CONTRACTS.md`. Ada dua topik/format baru yang perlu disetujui: `room/alert/rejected` dan format telemetri/feedback.

**Orang 2 (audio)**: contoh upload dari ESP32-S3:
```cpp
HTTPClient http;
http.begin("http://192.168.43.10:1880/api/voice");   // ganti IP laptop
http.addHeader("Content-Type", "audio/wav");
http.setTimeout(20000);                              // STT + NLP bisa 2-6 detik
int code = http.POST(wavBuffer, wavSize);            // header 44 byte + PCM 16 kHz/16-bit/mono
// 200 = ACCEPTED, 422 = REJECTED (bunyikan buzzer), 400 = format WAV salah
String resp = http.getString();
http.end();
```
Untuk menguji tanpa laptop menjalankan Gemini asli, pakai mock (bagian 6B).

## 11. Skenario demo (checklist)

- [ ] **S1** "Hai Nama, nyalakan kipas" -> `room/command/now` (kipas, turn_on) < 3 detik, dashboard & log update
- [ ] **S2** "Kalau ruangan kosong 1 menit, matikan lampu" -> `room/rules/new` (room_empty_sec >= 60), muncul di tabel rule; setelah ESP32 mengeksekusi -> feedback `rule_executed` -> toast + push Blynk
- [ ] **S3** "Matikan AC" -> `room/command/now` (ac, turn_off)
- [ ] **S4** "Buka pintu brankas" / "Set suhu ke 500 derajat" -> **DITOLAK**, tidak ada publish command/rule, log REJECTED merah, `room/alert/rejected` terkirim (buzzer ESP32)
- [ ] Cadangan: semua skenario lewat teks dashboard & tombol manual kalau suara bermasalah

## 12. Keamanan

- `.env` berisi API key, sudah ada di `.gitignore`. **Jangan** commit atau kirim lewat chat. Kalau bocor, buat key baru di AI Studio.
- Broker `allow_anonymous true` dan endpoint `/api/*` tanpa autentikasi hanya untuk jaringan lokal saat demo.
- Validator adalah pertahanan utama. Prompt Gemini hanya membantu, jadi jangan melonggarkan whitelist.

## 13. Status pengujian (jujur)

**Sudah dites** (Node-RED 5.0 + Dashboard 2.0 v1.37, broker Aedes, mock Gemini): flow ter-load tanpa error, 20 widget dashboard terdaftar, validator 28 kasus, fungsi pendukung 27 kasus, smoke test 14/14 (4 skenario wajib, upload WAV, error 400), jalur gagal (tanpa API key, Gemini tak terjangkau, HTTP 500 dengan retry tepat 1x).

**Belum bisa dites di lingkunganku**, jadi tolong cek sendiri:
- Gemini **asli**, terutama akurasi STT Bahasa Indonesia dari audio ESP32 yang berisik (siapkan tuning prompt)
- Tampilan visual dashboard di browser (widget terdaftar dengan benar, tapi saya belum melihat render-nya)
- Integrasi **Blynk asli** (logikanya dites, pemanggilan API ke blynk.cloud belum)
- Mosquitto asli (yang dites memakai broker Aedes; perilakunya sama untuk kasus ini)
- Ketersediaan model `gemini-3.5-flash-lite` di free tier akunmu
