#include <Arduino.h>
#include "SharedTypes.h"
#include "SensorComm.h"

void Task_SensorComm(void* pvParameters) {
    (void)pvParameters;
    uint32_t lastMotionStamp = millis();
    uint32_t cycle = 0;

    for (;;) {
        if (xSemaphoreTake(mtxSensor, pdMS_TO_TICKS(100)) == pdTRUE) {
            bool motionNow = (cycle % 6 == 0);
            if (motionNow) {
                lastMotionStamp = millis();
            }
            currentSensor.pirMotion = motionNow;
            currentSensor.lastMotionMs = lastMotionStamp;
            currentSensor.tempC = 27.0f + static_cast<float>(cycle % 5);
            currentSensor.humPct = 60.0f + static_cast<float>((cycle % 4) * 2);
            currentSensor.isValid = true;
            xSemaphoreGive(mtxSensor);

            Serial.printf("[SensorMock] Temp: %.1f C | Hum: %.1f %% | PIR: %d | LastMotionMs: %u\n",
                          currentSensor.tempC,
                          currentSensor.humPct,
                          currentSensor.pirMotion ? 1 : 0,
                          currentSensor.lastMotionMs);
            cycle++;
        }
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
