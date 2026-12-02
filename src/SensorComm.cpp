#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <cstring>
#include <string>
#include "Config.h"
#include "SharedTypes.h"
#include "SensorComm.h"

struct __attribute__((packed)) SensorAdvPayload {
    uint16_t companyId;
    uint8_t  nodeId;
    uint8_t  motion;
    int16_t  temp_x100;
    uint16_t hum_x100;
};

class SensorBLECallback : public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) override {
        if (!advertisedDevice.haveName()) return;
        if (advertisedDevice.getName() != "SMARTROOM_NODE") return;
        if (!advertisedDevice.haveManufacturerData()) return;

        std::string rawMfg = advertisedDevice.getManufacturerData();
        if (rawMfg.size() != sizeof(SensorAdvPayload)) return;

        SensorAdvPayload data{};
        memcpy(&data, rawMfg.data(), sizeof(SensorAdvPayload));
        if (data.companyId != 0xFFFF) return;

        if (mtxSensor != nullptr && xSemaphoreTake(mtxSensor, pdMS_TO_TICKS(100)) == pdTRUE) {
            uint32_t now = millis();
            bool firstPacket = (currentSensor.lastUpdateMs == 0);
            currentSensor.pirMotion    = (data.motion == 1);
            currentSensor.tempC        = static_cast<float>(data.temp_x100) / 100.0f;
            currentSensor.humPct       = static_cast<float>(data.hum_x100) / 100.0f;
            currentSensor.lastUpdateMs = now;
            currentSensor.isValid      = true;

            if (currentSensor.pirMotion || firstPacket) {
                currentSensor.lastMotionMs = now;
            }
            xSemaphoreGive(mtxSensor);

            Serial.printf("[SensorComm] BLE RX <- Motion:%d | Suhu:%.2f C | Hum:%.2f %%\n",
                          currentSensor.pirMotion ? 1 : 0,
                          currentSensor.tempC,
                          currentSensor.humPct);
        }
    }
};

void Task_SensorComm(void* pvParameters) {
    (void)pvParameters;
    Serial.println("[Task_SensorComm] Memulai BLE Passive Scanner di Core 0...");

    BLEDevice::init("ESP32S3_HUB");
    BLEScan* pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new SensorBLECallback(), true);
    pBLEScan->setActiveScan(false);
    pBLEScan->setInterval(100);
    pBLEScan->setWindow(80);

    for (;;) {
        pBLEScan->start(2, false);
        pBLEScan->clearResults();

        if (mtxSensor != nullptr && xSemaphoreTake(mtxSensor, pdMS_TO_TICKS(100)) == pdTRUE) {
            if (currentSensor.isValid && (millis() - currentSensor.lastUpdateMs > BLE_SENSOR_TIMEOUT_MS)) {
                currentSensor.isValid = false;
                Serial.println("[SensorComm] WARNING: Node Sensor BLE tidak merespons (>35s), status offline.");
            }
            xSemaphoreGive(mtxSensor);
        }
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}
