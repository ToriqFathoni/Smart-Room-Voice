#pragma once
#include <Arduino.h>

void Task_MQTTHandler(void* pvParameters);
void publishFeedback(const char* status, const char* detail);
void publishTypedFeedback(const char* type, const char* target, const char* action, const char* detail);
