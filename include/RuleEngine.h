#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>

void Task_RuleEngine(void* pvParameters);
void vRuleEvalTimerCallback(TimerHandle_t xTimer);
