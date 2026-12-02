#include <Arduino.h>
#include <cstring>
#include "Config.h"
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

SensorData currentSensor = {false, 0, 0, 0.0f, 0.0f, false};
ActuatorState currentActuators = {false, false, false, 24};
RuleItem activeRules[10] = {};

void setup() {
    Serial.begin(115200);
    delay(400);

    Serial.println("\n======================================================");
    Serial.println("  Smart Room Voice & NLP Control — ESP32-S3 Main Hub");
    Serial.println("======================================================");

    if (psramFound()) {
        Serial.printf("[Boot] PSRAM OK - Total: %u bytes, Free: %u bytes\n",
                      ESP.getPsramSize(),
                      ESP.getFreePsram());
    } else {
        Serial.println("[Boot] WARNING: PSRAM tidak terdeteksi (pastikan board N16R8/N8R8 qio_opi)");
    }

    memset(&currentSensor, 0, sizeof(currentSensor));
    memset(&currentActuators, 0, sizeof(currentActuators));
    currentActuators.acTemp = 24;
    memset(activeRules, 0, sizeof(activeRules));

    qAudioToNet    = xQueueCreate(4, sizeof(AudioBufferMsg));
    qRuleToEngine  = xQueueCreate(10, sizeof(RuleItem));
    qCmdToActuator = xQueueCreate(12, sizeof(ActuatorCmd));

    mtxRules        = xSemaphoreCreateMutex();
    mtxSensor       = xSemaphoreCreateMutex();
    mtxActuator     = xSemaphoreCreateMutex();
    semWakeDetected = xSemaphoreCreateBinary();

    tmrRuleEval = xTimerCreate("RuleEvalTimer", pdMS_TO_TICKS(5000), pdTRUE, nullptr, vRuleEvalTimerCallback);
    tmrRecStop  = xTimerCreate("RecStopTimer", pdMS_TO_TICKS(VOICE_RECORD_MS), pdFALSE, nullptr, vRecStopTimerCallback);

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
        Serial.println("[Boot] FATAL: Gagal menginisialisasi primitif FreeRTOS!");
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    if (xTimerStart(tmrRuleEval, pdMS_TO_TICKS(100)) != pdPASS) {
        Serial.println("[Boot] ERROR: Gagal menjalankan tmrRuleEval");
    }

    // Core 0: Network (WiFi + HTTP + MQTT) & BLE Passive Scanner
    BaseType_t t1 = xTaskCreatePinnedToCore(Task_MQTTHandler, "Task_MQTTHandler", 8192, nullptr, 3, nullptr, 0);
    BaseType_t t2 = xTaskCreatePinnedToCore(Task_SensorComm,  "Task_SensorComm",  6144, nullptr, 2, nullptr, 0);

    // Core 1: Trigger/WakeWord, I2S WAV Recorder, Rule Engine, & Actuator Control
    BaseType_t t3 = xTaskCreatePinnedToCore(Task_WakeWord,        "Task_WakeWord",        4096, nullptr, 4, nullptr, 1);
    BaseType_t t4 = xTaskCreatePinnedToCore(Task_AudioCapture,    "Task_AudioCapture",    8192, nullptr, 4, nullptr, 1);
    BaseType_t t5 = xTaskCreatePinnedToCore(Task_RuleEngine,      "Task_RuleEngine",      4096, nullptr, 3, nullptr, 1);
    BaseType_t t6 = xTaskCreatePinnedToCore(Task_ActuatorControl, "Task_ActuatorControl", 4096, nullptr, 3, nullptr, 1);

    if (t1 != pdPASS || t2 != pdPASS || t3 != pdPASS || t4 != pdPASS || t5 != pdPASS || t6 != pdPASS) {
        Serial.println("[Boot] FATAL: Gagal membuat satu atau lebih task SMP!");
        for (;;) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }

    Serial.println("[Boot] Seluruh 6 Task FreeRTOS SMP aktif (Core 0 & Core 1).");
    Serial.printf("[Boot] Tekan tombol PTT (GPIO %d) atau ketik 'r' + Enter di Serial untuk merekam suara.\n", PIN_PTT_BTN);
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
