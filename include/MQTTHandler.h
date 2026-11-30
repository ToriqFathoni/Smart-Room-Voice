#pragma once
#include <Arduino.h>

void Task_MQTTHandler(void* pvParameters);
void publishFeedback(const char* status, const char* detail);
