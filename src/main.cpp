#include <Arduino.h>
#include <cstring>
#include "SharedTypes.h"
#include "MQTTHandler.h"
#include "RuleEngine.h"
#include "ActuatorDriver.h"
#include "AudioPipeline.h"
#include "SensorComm.h"

QueueHandle_t qAudioToNet = nullptr;
QueueHandle_t qRuleToEngine = nullptr;
QueueHandle_t qCmdToActuator = nullptr;

SemaphoreHandle_t mtxRules = nullptr;
SemaphoreHandle_t mtxSensor = nullptr;
SemaphoreHandle_t mtxActuator = nullptr;
SemaphoreHandle_t semWakeDetected = nullptr;

TimerHandle_t tmrRuleEval = nullptr;
TimerHandle_t tmrRecStop = nullptr;

SensorData currentSensor = {false, 0, 0.0f, 0.0f, false};
RuleItem activeRules[10] = {};

void setup() {
    Serial.begin(115200);
    delay(500);

    if (psramFound()) {
        Serial.printf("[Boot] PSRAM OK - Total: %u bytes, Free: %u bytes\n",
                      ESP.getPsramSize(),
                      ESP.getFreePsram());
    } else {
        Serial.println("[Boot] PSRAM NOT FOUND");
    }

    memset(&currentSensor, 0, sizeof(currentSensor));
    memset(activeRules, 0, sizeof(activeRules));

    qAudioToNet = xQueueCreate(4, sizeof(AudioBufferMsg));
    qRuleToEngine = xQueueCreate(10, sizeof(RuleItem));
    qCmdToActuator = xQueueCreate(10, sizeof(ActuatorCmd));

    mtxRules = xSemaphoreCreateMutex();
    mtxSensor = xSemaphoreCreateMutex();
    mtxActuator = xSemaphoreCreateMutex();
    semWakeDetected = xSemaphoreCreateBinary();

    tmrRuleEval = xTimerCreate("RuleEvalTimer", pdMS_TO_TICKS(5000), pdTRUE, nullptr, vRuleEvalTimerCallback);
    tmrRecStop = xTimerCreate("RecStopTimer", pdMS_TO_TICKS(5000), pdFALSE, nullptr, vRecStopTimerCallback);

    bool primitivesOk = (qAudioToNet != nullptr) &&
                        (qRuleToEngine != nullptr) &&
                        (qCmdToActuator != nullptr) &&
                        (mtxRules != nullptr) &&
                        (mtxSensor != nullptr) &&
                        (mtxActuator != nullptr) &&
                        (semWakeDetected != nullptr) &&
                        (tmrRuleEval != nullptr) &&
                        (tmrRecStop != nullptr);

    if (!primitivesOk) {
        Serial.println("[Boot] FATAL: Failed to initialize FreeRTOS primitives");
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    if (xTimerStart(tmrRuleEval, pdMS_TO_TICKS(100)) != pdPASS) {
        Serial.println("[Boot] ERROR: Failed to start tmrRuleEval");
    }

    BaseType_t t1 = xTaskCreatePinnedToCore(Task_MQTTHandler, "Task_MQTTHandler", 8192, nullptr, 3, nullptr, 0);
    BaseType_t t2 = xTaskCreatePinnedToCore(Task_SensorComm, "Task_SensorComm", 4096, nullptr, 2, nullptr, 0);

    BaseType_t t3 = xTaskCreatePinnedToCore(Task_WakeWord, "Task_WakeWord", 8192, nullptr, 4, nullptr, 1);
    BaseType_t t4 = xTaskCreatePinnedToCore(Task_AudioCapture, "Task_AudioCapture", 8192, nullptr, 4, nullptr, 1);
    BaseType_t t5 = xTaskCreatePinnedToCore(Task_RuleEngine, "Task_RuleEngine", 4096, nullptr, 3, nullptr, 1);
    BaseType_t t6 = xTaskCreatePinnedToCore(Task_ActuatorControl, "Task_ActuatorControl", 4096, nullptr, 3, nullptr, 1);

    if (t1 != pdPASS || t2 != pdPASS || t3 != pdPASS || t4 != pdPASS || t5 != pdPASS || t6 != pdPASS) {
        Serial.println("[Boot] FATAL: Failed to create one or more tasks");
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    Serial.println("[Boot] Smart Room ESP32-S3 SMP Tasks Initialized");
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
