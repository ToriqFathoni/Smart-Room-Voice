#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/timers.h>

struct SensorData {
    bool pirMotion;
    uint32_t lastMotionMs;
    float tempC;
    float humPct;
    bool isValid;
};

struct ActuatorCmd {
    char target[16];
    char action[16];
};

struct RuleItem {
    bool active;
    char target[16];
    char action[16];
    char triggerType[20];
    char comparator[4];
    float triggerValue;
    bool triggered;
};

struct AudioBufferMsg {
    uint8_t* wavPtr;
    size_t wavLen;
};

extern QueueHandle_t qAudioToNet;
extern QueueHandle_t qRuleToEngine;
extern QueueHandle_t qCmdToActuator;

extern SemaphoreHandle_t mtxRules;
extern SemaphoreHandle_t mtxSensor;
extern SemaphoreHandle_t mtxActuator;
extern SemaphoreHandle_t semWakeDetected;

extern TimerHandle_t tmrRuleEval;
extern TimerHandle_t tmrRecStop;

extern SensorData currentSensor;
extern RuleItem activeRules[10];
