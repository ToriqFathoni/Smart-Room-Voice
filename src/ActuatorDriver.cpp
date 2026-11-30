#include <Arduino.h>
#include "SharedTypes.h"
#include "ActuatorDriver.h"

void Task_ActuatorControl(void* pvParameters) {
    (void)pvParameters;
    ActuatorCmd cmd{};

    for (;;) {
        if (xQueueReceive(qCmdToActuator, &cmd, pdMS_TO_TICKS(1000)) == pdTRUE) {
            if (xSemaphoreTake(mtxActuator, pdMS_TO_TICKS(100)) == pdTRUE) {
                Serial.printf("[Actuator] Target: %s | Action: %s\n", cmd.target, cmd.action);
                xSemaphoreGive(mtxActuator);
            }
        }
    }
}
