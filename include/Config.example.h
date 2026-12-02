#pragma once
#include <Arduino.h>

// =====================================================================
// 1. KONFIGURASI JARINGAN & BACKEND (WAJIB DISESUAIKAN SEBELUM DEMO!)
//    Salin file ini menjadi "include/Config.h" lalu isi sesuai hotspot.
// =====================================================================
#define WIFI_SSID               "YOUR_WIFI_SSID"
#define WIFI_PASS               "YOUR_WIFI_PASSWORD"

// Cek IPv4 laptop lewat "ipconfig" (berubah bila ganti Wi-Fi/hotspot!)
#define MQTT_BROKER             "192.168.1.100"
#define MQTT_PORT               1883
#define MQTT_USER               ""
#define MQTT_PASS               ""

// Endpoint Node-RED untuk upload rekaman WAV 16 kHz mono
#define NODE_RED_VOICE_URL      "http://192.168.1.100:1880/api/voice"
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

// IR Transmitter KY-005 (+ NPN 2N2222 + Resistor 100-220 Ohm ke Base)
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
// 4. KODE RAW IR AC PRESET SUHU (HASIL REKAMAN KY-022 [env:ir-capture])
//    Isi 3 preset suhu dari remote AC asli Anda: 20°C (Dingin), 24°C (Normal), 26°C (Hemat), & OFF
// =====================================================================
static const uint16_t IR_RAW_AC_ON_20[] = {
    9000, 4500,
    560, 560,  560, 560,  560, 1690, 560, 560,  560, 560,  560, 1690, 560, 560,  560, 560,
    560, 1690, 560, 1690, 560, 560,  560, 1690, 560, 1690, 560, 560,  560, 1690, 560, 1690,
    560, 560,  560, 1690, 560, 560,  560, 560,  560, 560,  560, 560,  560, 560,  560, 560,
    560, 1690, 560, 560,  560, 1690, 560, 1690, 560, 1690, 560, 1690, 560, 1690, 560, 1690,
    560
};

static const uint16_t IR_RAW_AC_ON_24[] = {
    9000, 4500,
    560, 560,  560, 560,  560, 1690, 560, 560,  560, 560,  560, 1690, 560, 560,  560, 560,
    560, 1690, 560, 1690, 560, 560,  560, 1690, 560, 1690, 560, 560,  560, 1690, 560, 1690,
    560, 560,  560, 1690, 560, 560,  560, 560,  560, 560,  560, 560,  560, 560,  560, 560,
    560, 1690, 560, 560,  560, 1690, 560, 1690, 560, 1690, 560, 1690, 560, 1690, 560, 1690,
    560
};

static const uint16_t IR_RAW_AC_ON_26[] = {
    9000, 4500,
    560, 560,  560, 560,  560, 1690, 560, 560,  560, 560,  560, 1690, 560, 560,  560, 560,
    560, 1690, 560, 1690, 560, 560,  560, 1690, 560, 1690, 560, 560,  560, 1690, 560, 1690,
    560, 560,  560, 1690, 560, 560,  560, 560,  560, 560,  560, 560,  560, 560,  560, 560,
    560, 1690, 560, 560,  560, 1690, 560, 1690, 560, 1690, 560, 1690, 560, 1690, 560, 1690,
    560
};

static const uint16_t IR_RAW_AC_OFF[] = {
    9000, 4500,
    560, 560,  560, 560,  560, 1690, 560, 560,  560, 560,  560, 1690, 560, 560,  560, 560,
    560, 1690, 560, 1690, 560, 560,  560, 1690, 560, 1690, 560, 560,  560, 1690, 560, 1690,
    560, 1690, 560, 560,  560, 560,  560, 560,  560, 560,  560, 560,  560, 560,  560, 560,
    560, 560,  560, 1690, 560, 1690, 560, 1690, 560, 1690, 560, 1690, 560, 1690, 560, 1690,
    560
};
