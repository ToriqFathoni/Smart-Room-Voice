#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/timers.h>

struct SensorData {
    bool pirMotion;
    uint32_t lastMotionMs;
    uint32_t lastUpdateMs;
    float tempC;
    float humPct;
    bool isValid;
};

struct ActuatorState {
    bool lampuOn;
    bool kipasOn;
    bool acOn;
    uint8_t acTemp;     // Target suhu AC aktif (16-30 C, default 24)
};

struct ActuatorCmd {
    char target[16];    // "lampu" | "kipas" | "ac" | "buzzer"
    char action[16];    // "turn_on" | "turn_off" | "alert" | "ack" | "rec_start" | "rec_done"
    uint8_t acTemp;     // 0 = pakai suhu default/terakhir, atau 16-30 C untuk AC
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
extern ActuatorState currentActuators;
extern RuleItem activeRules[10];
