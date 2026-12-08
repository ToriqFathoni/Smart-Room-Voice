#pragma once
#include <Arduino.h>

// =====================================================================
// 1. KONFIGURASI JARINGAN & BACKEND (WAJIB DISESUAIKAN SEBELUM DEMO!)
//    Salin file ini menjadi "include/Config.h" lalu isi sesuai hotspot.
// =====================================================================
#define WIFI_SSID               "beli paket"
#define WIFI_PASS               "gantengkali"

// Cek IPv4 laptop lewat "ipconfig" (berubah bila ganti Wi-Fi/hotspot!)
#define MQTT_BROKER             "10.11.71.194"
#define MQTT_PORT               1883
#define MQTT_USER               ""
#define MQTT_PASS               ""

// Endpoint Node-RED untuk upload rekaman WAV 16 kHz mono
#define NODE_RED_VOICE_URL      "http://10.11.71.194:1880/api/voice"
#define HTTP_VOICE_TIMEOUT_MS   20000

// =====================================================================
// 2. PINOUT HARDWARE ESP32-S3 #1 (MAIN HUB — N16R8 AMAN)
//    JANGAN gunakan GPIO 26-37 (Octal PSRAM/Flash), 19-20 (USB), 43-44 (UART0)
// =====================================================================
// Mic I2S INMP441 (pin L/R di INMP441 sambung ke GND untuk kanal Left/Mono)
#define PIN_I2S_SCK             4
#define PIN_I2S_WS              5
#define PIN_I2S_SD              6

// Aktuator Relay 2-Channel
#define PIN_RELAY_LAMPU         10
#define PIN_RELAY_KIPAS         11
// Set 1 untuk modul relay Active-LOW (umum di pasaran), ubah ke 0 jika Active-HIGH
#define RELAY_ACTIVE_LOW        1

// IR Transmitter KY-005 (Active-HIGH lewat Hardware RMT 38 kHz)
// Catatan pinout TO-92 (sisi datar/tulisan menghadap Anda, kiri -> kanan):
//   - BC547C        : C - B - E (Collector - Base - Emitter)
//   - 2N2222 / S8050: E - B - C (Emitter - Base - Collector)
#define PIN_IR_TX               12
#define IR_CARRIER_HZ           38000

// Buzzer Peringatan & Tombol Push-to-Talk (sambung antara GPIO 14 dan GND)
#define PIN_BUZZER              13
#define BUZZER_IS_PASSIVE       0       // 0 = Active Buzzer (KY-012 / 2-pin DC), 1 = Passive Buzzer (KY-006 PWM)
#define PIN_PTT_BTN             14

// Onboard WS2812 RGB LED pada ESP32-S3-DevKitC-1 (Biru=Rekam, Hijau=OK, Merah=Tolak)
#define PIN_RGB_LED             48

// Pin IR Receiver KY-022 khusus saat memakai mode kalibrasi [env:ir-capture]
#define PIN_IR_RX_CAPTURE       15

// =====================================================================
// 3. PARAMETER AUDIO & SENSOR BLE
// =====================================================================
#define AUDIO_SAMPLE_RATE       16000
#define VOICE_RECORD_MS         8000    // Durasi rekam MAKSIMAL 8 detik (~256 KB di PSRAM)
#define VOICE_MIN_RECORD_MS     1800    // Durasi minimal 1.8 detik sebelum cek hening
#define VOICE_SILENCE_STOP_MS   1200    // Auto-stop otomatis setelah 1.2 detik hening (hemat waktu & kuota!)
#define VOICE_SILENCE_RMS_THRESH 900    // AC-RMS di bawah angka ini dianggap hening
#define AUDIO_GAIN_SHIFT        15      // Shift 32-bit I2S INMP441 ke 16-bit PCM (15 = normal, 16 = lebih pelan)

// Mode dengar kontinu: 1 = Mic INMP441 selalu mendengarkan suara otomatis (tanpa perlu pencet tombol)
// Set 0 jika ingin hanya merekam saat tombol PTT / Serial 'r' ditekan
#define WAKE_WORD_PHRASE        "Woi Suki"
#define ENABLE_AUTO_VOICE_WAKE  1
#define VOICE_WAKE_RMS_THRESH   2200    // Ambang AC-RMS (setelah hapus DC offset); naikkan jika ruangan ramai
#define AUDIO_PREROLL_MS        450     // Simpan 450ms audio sebelum trigger agar kata "Woi" tidak terpotong!

// Batas waktu tanpa paket BLE sebelum sensor dianggap offline (ms)
#define BLE_SENSOR_TIMEOUT_MS   35000

// Interval kirim telemetri MQTT ke Dashboard Node-RED (ms)
#define TELEMETRY_INTERVAL_MS   5000

// =====================================================================
// 4. KODE RAW IR AC PRESET SUHU (HASIL REKAMAN ASLI KY-022 — PROTOKOL GREE 139 PULSA)
// =====================================================================
static const uint16_t IR_RAW_AC_ON_20[] = {
    9043, 4463, 675, 1635, 675, 531, 674, 532, 675, 1634, 674, 532,
    675, 531, 675, 532, 676, 531, 675, 532, 674, 532, 675, 1633,
    675, 533, 673, 532, 675, 532, 675, 531, 677, 530, 675, 531,
    675, 531, 675, 532, 674, 532, 676, 532, 674, 1633, 675, 1633,
    674, 531, 675, 532, 675, 531, 676, 530, 675, 532, 674, 1633,
    676, 531, 675, 1633, 674, 532, 675, 532, 675, 1634, 675, 531,
    676, 19963, 677, 529, 674, 532, 676, 531, 676, 531, 674, 532,
    677, 531, 675, 531, 675, 531, 676, 529, 677, 530, 676, 530,
    677, 530, 676, 532, 676, 1631, 676, 531, 676, 531, 674, 531,
    676, 530, 676, 531, 675, 531, 675, 531, 675, 530, 678, 529,
    676, 530, 676, 533, 675, 531, 674, 531, 676, 531, 675, 1633,
    675, 531, 676, 530, 676, 1631, 677
};

static const uint16_t IR_RAW_AC_ON_24[] = {
    9068, 4460, 676, 1632, 675, 535, 673, 531, 674, 1634, 674, 532,
    674, 531, 674, 534, 674, 532, 675, 532, 675, 532, 673, 533,
    674, 1633, 674, 534, 673, 533, 675, 532, 673, 533, 674, 532,
    675, 532, 675, 531, 674, 532, 675, 532, 674, 1634, 676, 1632,
    675, 531, 674, 533, 675, 532, 674, 532, 673, 532, 675, 1634,
    675, 533, 672, 1634, 675, 533, 673, 532, 674, 1634, 674, 532,
    675, 19963, 675, 532, 674, 532, 675, 532, 676, 530, 676, 531,
    675, 531, 676, 531, 675, 531, 676, 530, 677, 530, 676, 530,
    676, 531, 675, 531, 675, 1633, 675, 532, 674, 532, 674, 531,
    675, 532, 675, 532, 675, 530, 676, 533, 674, 530, 676, 531,
    676, 530, 676, 531, 674, 532, 675, 531, 675, 531, 675, 1634,
    673, 532, 676, 1632, 674, 1634, 675
};

static const uint16_t IR_RAW_AC_ON_26[] = {
    9066, 4465, 676, 1633, 674, 532, 674, 531, 677, 1633, 674, 532,
    673, 533, 674, 533, 675, 531, 675, 532, 674, 1633, 675, 531,
    676, 1632, 675, 531, 674, 532, 675, 531, 675, 532, 677, 532,
    672, 532, 674, 533, 674, 533, 673, 532, 675, 1633, 675, 1633,
    676, 532, 673, 531, 676, 532, 675, 531, 674, 533, 673, 1634,
    673, 531, 677, 1633, 676, 531, 674, 531, 674, 1634, 674, 532,
    675, 19963, 677, 530, 676, 531, 676, 531, 675, 531, 675, 531,
    676, 531, 676, 530, 674, 532, 677, 530, 675, 531, 675, 531,
    676, 531, 675, 530, 677, 1633, 674, 532, 675, 531, 677, 530,
    675, 532, 674, 532, 676, 531, 674, 532, 675, 531, 675, 530,
    676, 532, 675, 531, 676, 531, 678, 529, 675, 531, 676, 1632,
    675, 1633, 677, 1631, 675, 1631, 677
};

static const uint16_t IR_RAW_AC_OFF[] = {
    9040, 4465, 677, 1633, 674, 533, 675, 531, 675, 531, 676, 531,
    674, 532, 676, 530, 677, 531, 675, 531, 675, 1633, 674, 531,
    675, 1633, 675, 532, 674, 531, 675, 532, 674, 532, 674, 533,
    673, 534, 674, 531, 674, 534, 674, 531, 674, 1633, 675, 532,
    674, 533, 673, 533, 675, 531, 676, 531, 675, 532, 673, 1634,
    675, 532, 674, 1632, 676, 531, 675, 532, 675, 1634, 673, 532,
    675, 19962, 674, 534, 675, 531, 675, 532, 674, 531, 675, 531,
    676, 530, 676, 532, 674, 532, 674, 532, 674, 534, 674, 530,
    676, 531, 674, 532, 675, 1631, 678, 532, 675, 531, 674, 531,
    674, 532, 675, 532, 674, 532, 675, 531, 674, 533, 675, 531,
    676, 530, 675, 532, 674, 532, 674, 533, 674, 532, 674, 1634,
    675, 1632, 674, 1635, 672, 535, 672
};
