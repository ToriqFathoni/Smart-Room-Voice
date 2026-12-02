# Spesifikasi & Kode Integrasi: Orang 2 dan Orang 3

## Bagian A: Orang 2 (Audio Pipeline, Wake Word & Actuator Specialist)
- Hardware: Mic I2S INMP441, Relay 2-Ch (`lampu`, `kipas`), IR Receiver KY-022, IR Transmitter KY-005 + NPN 2N2222/BC547 + Resistor 100 Ohm (5V), Buzzer, LED indikator, tombol Push-to-Talk.
- Firmware di ESP32-S3 #1:
  - `ActuatorDriver.h` (`Task_ActuatorControl`, Core 1, Prio 3): baca `qCmdToActuator`, kontrol Relay/IR/Buzzer, update status via `mtxActuator`.
  - `AudioPipeline.h` (`Task_WakeWord` & `Task_AudioCapture`, Core 1, Prio 4): `ESP-SR` / Push-to-Talk -> rekam WAV 44-byte header (`RIFF....WAVE`) + PCM 16 kHz 16-bit mono (3–5 detik, ~96–160 KB di PSRAM via `ps_malloc`) -> kirim via `POST http://<IP-LAPTOP>:1880/api/voice` (`Content-Type: audio/wav`, timeout >= 20000 ms). Respons `200` ACCEPTED, `422` REJECTED (bunyikan buzzer), `400` format WAV salah.

## Bagian B: Orang 3 (Sensor Node, BLE & Power Specialist)
- Wiring ESP32-S3 #2:
  - PIR HC-SR501: VCC -> 5V/VBUS, GND -> GND, OUT -> GPIO 4 (RTC GPIO valid 0–21 untuk EXT0 Deep Sleep Wakeup). Kalibrasi: Time Delay minimum (putar penuh ke kiri, 3–5s), Sensitivity 50%.
  - DHT22: VCC -> 3V3, GND -> GND, DATA -> GPIO 6 (pull-up 10 kOhm ke 3V3 jika 4-pin polos).
- Efisiensi Daya (Modul 8): Active BLE Broadcast ~80–120 mA (1.5 detik) vs Deep Sleep ~15–150 uA (Timer 10s + EXT0 PIR).
- Kontrak Integrasi di `main.ino` Orang 1: deklarasikan `RoomSensorData currentSensor;` dan `SemaphoreHandle_t mtxSensor = xSemaphoreCreateMutex();`, `#include "SensorComm.h"`, panggil `initSensorCommTask();` di `setup()`.

### Kode Final Orang 3 — `sensor_node.ino` (ESP32-S3 #2)
```cpp
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEAdvertising.h>
#include <DHT.h>
#include "esp_sleep.h"

#define PIN_PIR         GPIO_NUM_4
#define PIN_DHT         6
#define DHT_TYPE        DHT22
#define SLEEP_TIME_SEC  10
#define ADV_DURATION_MS 1500

DHT dht(PIN_DHT, DHT_TYPE);

struct __attribute__((packed)) SensorAdvPayload {
  uint16_t companyId;
  uint8_t  nodeId;
  uint8_t  motion;
  int16_t  temp_x100;
  uint16_t hum_x100;
};

RTC_DATA_ATTR float lastValidTemp = 25.0;
RTC_DATA_ATTR float lastValidHum  = 60.0;
RTC_DATA_ATTR uint32_t bootCount  = 0;

void setup() {
  Serial.begin(115200);
  delay(100);
  bootCount++;
  pinMode(PIN_PIR, INPUT);
  dht.begin();

  esp_sleep_wakeup_cause_t wakeup_reason = esp_sleep_get_wakeup_cause();
  bool pirTriggered = (wakeup_reason == ESP_SLEEP_WAKEUP_EXT0) || (digitalRead(PIN_PIR) == HIGH);

  Serial.printf("\n[BOOT #%u] Wakeup Reason: %s\n", bootCount,
                (wakeup_reason == ESP_SLEEP_WAKEUP_EXT0) ? "PIR MOTION (EXT0)" : "TIMER / RESET");

  uint8_t motionState = (digitalRead(PIN_PIR) == HIGH || pirTriggered) ? 1 : 0;
  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (!isnan(t) && !isnan(h)) {
    lastValidTemp = t;
    lastValidHum  = h;
  } else {
    Serial.println("[SENSOR] DHT22 memakai nilai cache RTC terakhir.");
  }

  Serial.printf("[DATA] Motion: %d | Suhu: %.2f C | Hum: %.2f %%\n",
                motionState, lastValidTemp, lastValidHum);

  BLEDevice::init("SMARTROOM_NODE");
  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();

  SensorAdvPayload payload;
  payload.companyId = 0xFFFF;
  payload.nodeId    = 1;
  payload.motion    = motionState;
  payload.temp_x100 = (int16_t)(lastValidTemp * 100);
  payload.hum_x100  = (uint16_t)(lastValidHum * 100);

  BLEAdvertisementData advData;
  advData.setFlags(0x06);
  advData.setName("SMARTROOM_NODE");
  String mfgData((char*)&payload, sizeof(payload));
  advData.setManufacturerData(mfgData);

  pAdvertising->setAdvertisementData(advData);
  pAdvertising->setScanResponse(false);
  pAdvertising->setMinPreferred(0x06);
  pAdvertising->start();

  Serial.println("[BLE] Broadcasting data sensor selama 1.5 detik...");
  delay(ADV_DURATION_MS);
  pAdvertising->stop();
  BLEDevice::deinit(true);

  esp_sleep_enable_timer_wakeup((uint64_t)SLEEP_TIME_SEC * 1000000ULL);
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
```

### Kode Final Orang 3 — `SensorComm.h` (ESP32-S3 #1 milik Orang 1)
```cpp
#ifndef SENSOR_COMM_H
#define SENSOR_COMM_H

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

struct RoomSensorData {
  bool     motionDetected;
  float    temperature;
  float    humidity;
  uint32_t lastMotionMillis;
  uint32_t lastUpdateMillis;
  bool     sensorOnline;
};

extern RoomSensorData currentSensor;
extern SemaphoreHandle_t mtxSensor;

struct __attribute__((packed)) SensorAdvPayload {
  uint16_t companyId;
  uint8_t  nodeId;
  uint8_t  motion;
  int16_t  temp_x100;
  uint16_t hum_x100;
};

static BLEScan* pBLEScan = nullptr;

class SensorBLECallback : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice advertisedDevice) override {
    if (!advertisedDevice.haveName()) return;
    if (advertisedDevice.getName() != "SMARTROOM_NODE") return;

    if (advertisedDevice.haveManufacturerData()) {
      String rawMfg = advertisedDevice.getManufacturerData();
      if (rawMfg.length() == sizeof(SensorAdvPayload)) {
        SensorAdvPayload data;
        memcpy(&data, rawMfg.c_str(), sizeof(SensorAdvPayload));

        if (data.companyId == 0xFFFF) {
          if (mtxSensor != NULL && xSemaphoreTake(mtxSensor, pdMS_TO_TICKS(100)) == pdTRUE) {
            uint32_t now = millis();
            currentSensor.motionDetected   = (data.motion == 1);
            currentSensor.temperature      = data.temp_x100 / 100.0f;
            currentSensor.humidity         = data.hum_x100 / 100.0f;
            currentSensor.lastUpdateMillis = now;
            currentSensor.sensorOnline     = true;
            if (currentSensor.motionDetected) {
              currentSensor.lastMotionMillis = now;
            }
            xSemaphoreGive(mtxSensor);

            Serial.printf("[SensorComm] BLE RX -> Motion:%d | T:%.2fC | H:%.2f%%\n",
                          currentSensor.motionDetected,
                          currentSensor.temperature,
                          currentSensor.humidity);
          }
        }
      }
    }
  }
};

void Task_SensorComm(void *pvParameters) {
  Serial.println("[Task_SensorComm] Memulai BLE Passive Scanner di Core 0...");
  BLEDevice::init("ESP32S3_HUB");
  pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new SensorBLECallback(), true);
  pBLEScan->setActiveScan(false);
  pBLEScan->setInterval(100);
  pBLEScan->setWindow(80);

  for (;;) {
    pBLEScan->start(2, false);
    pBLEScan->clearResults();

    if (mtxSensor != NULL && xSemaphoreTake(mtxSensor, pdMS_TO_TICKS(100)) == pdTRUE) {
      if (currentSensor.sensorOnline && (millis() - currentSensor.lastUpdateMillis > 35000)) {
        currentSensor.sensorOnline = false;
        Serial.println("[Task_SensorComm] WARNING: Node Sensor offline (>35s)!");
      }
      xSemaphoreGive(mtxSensor);
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

inline void initSensorCommTask() {
  xTaskCreatePinnedToCore(
    Task_SensorComm,
    "Task_SensorComm",
    4096,
    NULL,
    2,
    NULL,
    0
  );
}

#endif
```
