#include <Arduino.h>
#include "SharedTypes.h"
#include "AudioPipeline.h"

void vRecStopTimerCallback(TimerHandle_t xTimer) {
    (void)xTimer;
}

void Task_WakeWord(void* pvParameters) {
    (void)pvParameters;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void Task_AudioCapture(void* pvParameters) {
    (void)pvParameters;
    for (;;) {
        if (xSemaphoreTake(semWakeDetected, pdMS_TO_TICKS(1000)) == pdTRUE) {
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}
