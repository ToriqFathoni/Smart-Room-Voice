#include <Arduino.h>
#include <cstring>
#include <cmath>
#include "SharedTypes.h"
#include "MQTTHandler.h"
#include "RuleEngine.h"

static TaskHandle_t ruleEngineTaskHandle = nullptr;

static bool compareMetric(float lhs, const char* comparator, float rhs) {
    if (strcmp(comparator, ">") == 0) {
        return lhs > rhs;
    }
    if (strcmp(comparator, ">=") == 0) {
        return lhs >= rhs;
    }
    if (strcmp(comparator, "<") == 0) {
        return lhs < rhs;
    }
    if (strcmp(comparator, "<=") == 0) {
        return lhs <= rhs;
    }
    if (strcmp(comparator, "==") == 0) {
        return fabsf(lhs - rhs) < 0.01f;
    }
    return false;
}

static void insertRule(const RuleItem& newRule) {
    if (xSemaphoreTake(mtxRules, pdMS_TO_TICKS(100)) == pdTRUE) {
        bool inserted = false;
        for (int i = 0; i < 10; ++i) {
            if (!activeRules[i].active) {
                activeRules[i] = newRule;
                activeRules[i].active = true;
                activeRules[i].triggered = false;
                inserted = true;
                break;
            }
        }
        xSemaphoreGive(mtxRules);
        if (inserted) {
            publishFeedback("ok", "rule_activated");
        } else {
            publishFeedback("error", "rule_slots_full");
        }
    } else {
        publishFeedback("error", "rule_insert_mutex_timeout");
    }
}

static void evaluateRules() {
    if (xSemaphoreTake(mtxRules, pdMS_TO_TICKS(100)) != pdTRUE) {
        return;
    }

    if (xSemaphoreTake(mtxSensor, pdMS_TO_TICKS(100)) != pdTRUE) {
        xSemaphoreGive(mtxRules);
        return;
    }

    SensorData snapshot = currentSensor;
    uint32_t nowMs = millis();

    if (snapshot.isValid) {
        for (int i = 0; i < 10; ++i) {
            RuleItem& rule = activeRules[i];
            if (!rule.active) {
                continue;
            }

            float metricValue = 0.0f;
            bool knownTrigger = true;

            if (strcmp(rule.triggerType, "room_empty_sec") == 0) {
                if (snapshot.pirMotion) {
                    metricValue = 0.0f;
                } else {
                    uint32_t elapsedMs = (nowMs >= snapshot.lastMotionMs) ? (nowMs - snapshot.lastMotionMs) : 0;
                    metricValue = static_cast<float>(elapsedMs) / 1000.0f;
                }
            } else if (strcmp(rule.triggerType, "temp_c") == 0) {
                metricValue = snapshot.tempC;
            } else if (strcmp(rule.triggerType, "hum_pct") == 0) {
                metricValue = snapshot.humPct;
            } else {
                knownTrigger = false;
            }

            if (!knownTrigger) {
                continue;
            }

            bool conditionMet = compareMetric(metricValue, rule.comparator, rule.triggerValue);
            if (conditionMet && !rule.triggered) {
                ActuatorCmd cmd{};
                strncpy(cmd.target, rule.target, sizeof(cmd.target) - 1);
                cmd.target[sizeof(cmd.target) - 1] = '\0';
                strncpy(cmd.action, rule.action, sizeof(cmd.action) - 1);
                cmd.action[sizeof(cmd.action) - 1] = '\0';

                if (xQueueSend(qCmdToActuator, &cmd, pdMS_TO_TICKS(100)) == pdTRUE) {
                    rule.triggered = true;
                    char detail[64];
                    snprintf(detail, sizeof(detail), "rule_fired:%s->%s", rule.target, rule.action);
                    publishFeedback("rule_triggered", detail);
                }
            } else if (!conditionMet && rule.triggered) {
                rule.triggered = false;
            }
        }
    }

    xSemaphoreGive(mtxSensor);
    xSemaphoreGive(mtxRules);
}

void vRuleEvalTimerCallback(TimerHandle_t xTimer) {
    (void)xTimer;
    if (ruleEngineTaskHandle != nullptr) {
        xTaskNotifyGive(ruleEngineTaskHandle);
    }
}

void Task_RuleEngine(void* pvParameters) {
    (void)pvParameters;
    ruleEngineTaskHandle = xTaskGetCurrentTaskHandle();

    RuleItem incomingRule{};
    for (;;) {
        while (xQueueReceive(qRuleToEngine, &incomingRule, 0) == pdTRUE) {
            insertRule(incomingRule);
        }

        if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100)) > 0) {
            while (xQueueReceive(qRuleToEngine, &incomingRule, 0) == pdTRUE) {
                insertRule(incomingRule);
            }
            evaluateRules();
        }
    }
}
