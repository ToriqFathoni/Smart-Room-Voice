#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>

void Task_WakeWord(void* pvParameters);
void Task_AudioCapture(void* pvParameters);
void vRecStopTimerCallback(TimerHandle_t xTimer);
