#include <Arduino.h>
#include <cstring>
#include "Config.h"
#include "SharedTypes.h"
#include "MQTTHandler.h"
#include "ActuatorDriver.h"

static constexpr uint8_t IR_LEDC_CH     = 0;
static constexpr uint8_t BUZZER_LEDC_CH = 2;

static inline uint8_t relayLevel(bool turnOn) {
#if RELAY_ACTIVE_LOW
    return turnOn ? LOW : HIGH;
#else
    return turnOn ? HIGH : LOW;
#endif
}

void setStatusRgb(uint8_t r, uint8_t g, uint8_t b) {
#ifdef PIN_RGB_LED
    neopixelWrite(PIN_RGB_LED, r, g, b);
#else
    (void)r; (void)g; (void)b;
#endif
}

static void buzzerToneMs(uint32_t freqHz, uint32_t durationMs) {
#if BUZZER_IS_PASSIVE
    ledcWriteTone(BUZZER_LEDC_CH, freqHz);
    vTaskDelay(pdMS_TO_TICKS(durationMs));
    ledcWriteTone(BUZZER_LEDC_CH, 0);
#else
    (void)freqHz;
    digitalWrite(PIN_BUZZER, HIGH);
    vTaskDelay(pdMS_TO_TICKS(durationMs));
    digitalWrite(PIN_BUZZER, LOW);
#endif
}

static void sendIrRaw38kHz(const uint16_t* timingsUs, size_t len) {
    if (timingsUs == nullptr || len == 0) return;

    // Kirim gelombang IR termodulasi carrier 38 kHz (siklus kerja ~33% = 85/255)
    for (size_t i = 0; i < len; ++i) {
        if ((i & 1U) == 0U) {
            ledcWrite(IR_LEDC_CH, 85);  // Mark (carrier ON)
        } else {
            ledcWrite(IR_LEDC_CH, 0);   // Space (carrier OFF)
        }
        delayMicroseconds(timingsUs[i]);
    }
    ledcWrite(IR_LEDC_CH, 0);
}

static void handleBuzzerPattern(const char* action) {
    if (strcmp(action, "rec_led_on") == 0) {
        setStatusRgb(0, 12, 48);    // Mode selalu-dengar: LED biru senyap (tanpa bunyi beep)
    } else if (strcmp(action, "rec_led_off") == 0) {
        setStatusRgb(0, 0, 0);
    } else if (strcmp(action, "rec_start") == 0) {
        setStatusRgb(0, 12, 48);    // Mode manual/PTT: LED biru + beep pendek
        buzzerToneMs(2200, 70);
    } else if (strcmp(action, "rec_done") == 0) {
        setStatusRgb(0, 0, 0);
        buzzerToneMs(1800, 45);
    } else if (strcmp(action, "ack") == 0) {
        setStatusRgb(0, 40, 10);    // Hijau: perintah diterima
        buzzerToneMs(2600, 55);
        vTaskDelay(pdMS_TO_TICKS(50));
        buzzerToneMs(3000, 70);
        setStatusRgb(0, 0, 0);
    } else if (strcmp(action, "alert") == 0) {
        // Skenario S4: 3x beep peringatan keras + kilatan merah
        for (int i = 0; i < 3; ++i) {
            setStatusRgb(50, 0, 0);
            buzzerToneMs(2400, 170);
            setStatusRgb(0, 0, 0);
            if (i < 2) vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

void Task_ActuatorControl(void* pvParameters) {
    (void)pvParameters;

    // Set level awal OFF sebelum pinMode agar relay tidak klik sesaat saat boot
    digitalWrite(PIN_RELAY_LAMPU, relayLevel(false));
    digitalWrite(PIN_RELAY_KIPAS, relayLevel(false));
    pinMode(PIN_RELAY_LAMPU, OUTPUT);
    pinMode(PIN_RELAY_KIPAS, OUTPUT);
    digitalWrite(PIN_RELAY_LAMPU, relayLevel(false));
    digitalWrite(PIN_RELAY_KIPAS, relayLevel(false));

    // Inisialisasi Buzzer
#if BUZZER_IS_PASSIVE
    ledcSetup(BUZZER_LEDC_CH, 2400, 8);
    ledcAttachPin(PIN_BUZZER, BUZZER_LEDC_CH);
    ledcWriteTone(BUZZER_LEDC_CH, 0);
#else
    digitalWrite(PIN_BUZZER, LOW);
    pinMode(PIN_BUZZER, OUTPUT);
#endif

    // Inisialisasi IR Transmitter KY-005 (38 kHz PWM)
    ledcSetup(IR_LEDC_CH, IR_CARRIER_HZ, 8);
    ledcAttachPin(PIN_IR_TX, IR_LEDC_CH);
    ledcWrite(IR_LEDC_CH, 0);

    setStatusRgb(0, 0, 0);

    ActuatorCmd cmd{};
    for (;;) {
        if (xQueueReceive(qCmdToActuator, &cmd, pdMS_TO_TICKS(1000)) == pdTRUE) {
            if (strcmp(cmd.target, "buzzer") == 0) {
                handleBuzzerPattern(cmd.action);
                continue;
            }

            bool turnOn = (strcmp(cmd.action, "turn_on") == 0);
            bool handled = false;

            if (xSemaphoreTake(mtxActuator, pdMS_TO_TICKS(100)) == pdTRUE) {
                if (strcmp(cmd.target, "lampu") == 0) {
                    digitalWrite(PIN_RELAY_LAMPU, relayLevel(turnOn));
                    currentActuators.lampuOn = turnOn;
                    handled = true;
                } else if (strcmp(cmd.target, "kipas") == 0) {
                    digitalWrite(PIN_RELAY_KIPAS, relayLevel(turnOn));
                    currentActuators.kipasOn = turnOn;
                    handled = true;
                } else if (strcmp(cmd.target, "ac") == 0) {
                    if (turnOn) {
                        uint8_t t = (cmd.acTemp >= 16 && cmd.acTemp <= 30)
                            ? cmd.acTemp
                            : (currentActuators.acTemp >= 16 ? currentActuators.acTemp : 24);
                        currentActuators.acTemp = t;
                        if (t <= 21) {
                            sendIrRaw38kHz(IR_RAW_AC_ON_20, sizeof(IR_RAW_AC_ON_20) / sizeof(IR_RAW_AC_ON_20[0]));
                        } else if (t <= 25) {
                            sendIrRaw38kHz(IR_RAW_AC_ON_24, sizeof(IR_RAW_AC_ON_24) / sizeof(IR_RAW_AC_ON_24[0]));
                        } else {
                            sendIrRaw38kHz(IR_RAW_AC_ON_26, sizeof(IR_RAW_AC_ON_26) / sizeof(IR_RAW_AC_ON_26[0]));
                        }
                        Serial.printf("[Actuator] AC IR ON -> Target suhu %u C\n", t);
                    } else {
                        sendIrRaw38kHz(IR_RAW_AC_OFF, sizeof(IR_RAW_AC_OFF) / sizeof(IR_RAW_AC_OFF[0]));
                    }
                    currentActuators.acOn = turnOn;
                    handled = true;
                }
                xSemaphoreGive(mtxActuator);
            }

            if (handled) {
                Serial.printf("[Actuator] EKSEKUSI -> Target: %s | Action: %s\n", cmd.target, cmd.action);
                publishTypedFeedback("command_executed", cmd.target, cmd.action, nullptr);
            } else {
                Serial.printf("[Actuator] Target tidak dikenal: %s\n", cmd.target);
            }
        }
    }
}
