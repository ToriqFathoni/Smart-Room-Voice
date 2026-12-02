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

void setup() {
    Serial.begin(115200);
    delay(80);
    bootCount++;

    pinMode(PIN_PIR, INPUT);
    dht.begin();

    esp_sleep_wakeup_cause_t wakeupReason = esp_sleep_get_wakeup_cause();
    bool pirTriggered = (wakeupReason == ESP_SLEEP_WAKEUP_EXT0) || (digitalRead(PIN_PIR) == HIGH);

    Serial.printf("\n[BOOT #%u] Wakeup Reason: %s\n",
                  bootCount,
                  (wakeupReason == ESP_SLEEP_WAKEUP_EXT0) ? "PIR MOTION (EXT0)" : "TIMER / RESET");

    uint8_t motionState = pirTriggered ? 1 : 0;
    float t = dht.readTemperature();
    float h = dht.readHumidity();

    if (!isnan(t) && !isnan(h)) {
        lastValidTemp = t;
        lastValidHum  = h;
    } else {
        Serial.println("[SENSOR] DHT22 memakai nilai cache RTC terakhir.");
    }

    Serial.printf("[DATA] Motion: %u | Suhu: %.2f C | Hum: %.2f %%\n",
                  motionState, lastValidTemp, lastValidHum);

    BLEDevice::init("SMARTROOM_NODE");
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
    BLEDevice::deinit(true);

    esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(SLEEP_TIME_SEC) * 1000000ULL);
    if (digitalRead(PIN_PIR) == LOW) {
        esp_sleep_enable_ext0_wakeup(PIN_PIR, 1);
        Serial.println("[SLEEP] Masuk Deep Sleep (Timer 10s + EXT0 PIR aktif)...");
    } else {
        Serial.println("[SLEEP] PIR masih HIGH, masuk Deep Sleep (Timer 10s saja)...");
    }

    Serial.flush();
    esp_deep_sleep_start();
}

void loop() {
}
