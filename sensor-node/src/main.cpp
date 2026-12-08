#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEAdvertising.h>
#include <DHT.h>
#include <string>
#include "esp_sleep.h"

// =====================================================================
// NODE SENSOR HEMAT DAYA — ESP32-S3 #2 (Orang 3)
// Upload perintah:  pio run -e sensor-node -t upload
// =====================================================================
#define PIN_PIR         GPIO_NUM_4   // RTC GPIO valid (0-21) untuk EXT0 Deep Sleep Wakeup
#define PIN_DHT         6            // Pin DATA DHT22 (tambahkan pull-up 10k ke 3V3 bila 4-pin polos)
#define DHT_TYPE        DHT22
#define SLEEP_TIME_SEC  10
#define ADV_DURATION_MS 1500
#ifndef ENABLE_DEEP_SLEEP
#define ENABLE_DEEP_SLEEP 1          // 1 = Deep Sleep hemat daya; 0 = tetap aktif agar port USB Serial (COM13) tidak putus
#endif

static DHT dht(PIN_DHT, DHT_TYPE);

struct __attribute__((packed)) SensorAdvPayload {
    uint16_t companyId;
    uint8_t  nodeId;
    uint8_t  motion;
    int16_t  temp_x100;
    uint16_t hum_x100;
};

RTC_DATA_ATTR float lastValidTemp = 26.5f;
RTC_DATA_ATTR float lastValidHum  = 60.0f;
RTC_DATA_ATTR uint32_t bootCount  = 0;

/**
 * @brief Jalankan satu siklus pembacaan PIR + DHT22, cetak ke Serial, dan broadcast BLE.
 */
static void runSensorAndBleCycle() {
    bootCount++;

    esp_sleep_wakeup_cause_t wakeupReason = esp_sleep_get_wakeup_cause();
    int pirPinState = digitalRead(PIN_PIR);
    bool pirTriggered = (wakeupReason == ESP_SLEEP_WAKEUP_EXT0) || (pirPinState == HIGH);

    Serial.printf("\n[BOOT #%u] Wakeup Reason: %s\n",
                  bootCount,
                  (wakeupReason == ESP_SLEEP_WAKEUP_EXT0) ? "PIR MOTION (EXT0)" : "TIMER / RESET");

    uint8_t motionState = pirTriggered ? 1 : 0;
    Serial.printf("[PIR] Pin GPIO%d: %s | Gerakan: %s (%u)\n",
                  static_cast<int>(PIN_PIR),
                  (pirPinState == HIGH) ? "HIGH" : "LOW",
                  motionState ? "TERDETEKSI" : "TIDAK ADA",
                  motionState);

    float t = dht.readTemperature();
    float h = dht.readHumidity();
    bool dhtValid = (!isnan(t) && !isnan(h));

    if (dhtValid) {
        lastValidTemp = t;
        lastValidHum  = h;
        Serial.printf("[DHT22] Pin GPIO%d OK -> Suhu: %.2f C | Kelembapan: %.2f %%\n",
                      PIN_DHT, t, h);
    } else {
        Serial.printf("[DHT22] Pin GPIO%d gagal dibaca (temp=%s, hum=%s), memakai cache RTC.\n",
                      PIN_DHT,
                      isnan(t) ? "NaN" : "OK",
                      isnan(h) ? "NaN" : "OK");
    }

    Serial.printf("[DATA] Motion: %u | Suhu: %.2f C | Hum: %.2f %% [%s]\n",
                  motionState, lastValidTemp, lastValidHum, dhtValid ? "LIVE" : "CACHE");

    BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();

    SensorAdvPayload payload{};
    payload.companyId = 0xFFFF;
    payload.nodeId    = 1;
    payload.motion    = motionState;
    payload.temp_x100 = static_cast<int16_t>(lastValidTemp * 100.0f);
    payload.hum_x100  = static_cast<uint16_t>(lastValidHum * 100.0f);

    BLEAdvertisementData advData;
    advData.setFlags(0x06);
    advData.setName("SMARTROOM_NODE");
    // Gunakan std::string dengan panjang eksplisit agar byte bernilai 0x00 tidak terpotong!
    std::string mfgData(reinterpret_cast<const char*>(&payload), sizeof(payload));
    advData.setManufacturerData(mfgData);

    pAdvertising->setAdvertisementData(advData);
    pAdvertising->setScanResponse(false);
    pAdvertising->setMinPreferred(0x06);
    pAdvertising->start();

    Serial.println("[BLE] Broadcasting paket SMARTROOM_NODE selama 1.5 detik...");
    delay(ADV_DURATION_MS);
    pAdvertising->stop();
}

void setup() {
    Serial.setTxBufferSize(1024);
    Serial.begin(115200);
#if !ENABLE_DEEP_SLEEP
    unsigned long waitStart = millis();
    while (!Serial && (millis() - waitStart < 2000)) {
        delay(10);
    }
    delay(1000);  // Beri waktu stabilisasi DHT22 setelah reset pada mode debug USB
#else
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_UNDEFINED) {
        delay(1000);  // Cold boot (power-on/reset): beri jeda 1s agar pembacaan DHT22 pertama langsung LIVE
    } else {
        delay(80);    // Bangun dari Deep Sleep: tetap hemat daya
    }
#endif

    pinMode(PIN_PIR, INPUT);
    dht.begin();
    BLEDevice::init("SMARTROOM_NODE");

#if ENABLE_DEEP_SLEEP
    runSensorAndBleCycle();
    BLEDevice::deinit(true);

    esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(SLEEP_TIME_SEC) * 1000000ULL);
    if (digitalRead(PIN_PIR) == LOW) {
        esp_sleep_enable_ext0_wakeup(PIN_PIR, 1);
        Serial.printf("[SLEEP] Masuk Deep Sleep (Timer %ds + EXT0 PIR aktif)...\n", SLEEP_TIME_SEC);
    } else {
        Serial.printf("[SLEEP] PIR masih HIGH, masuk Deep Sleep (Timer %ds saja)...\n", SLEEP_TIME_SEC);
    }

    Serial.flush();
    esp_deep_sleep_start();
#endif
}

void loop() {
#if !ENABLE_DEEP_SLEEP
    runSensorAndBleCycle();
    Serial.printf("[DEBUG] Mode USB Serial aktif (Deep Sleep nonaktif). Siklus berikutnya dalam %ds...\n",
                  SLEEP_TIME_SEC);
    delay(SLEEP_TIME_SEC * 1000UL);
#endif
}
