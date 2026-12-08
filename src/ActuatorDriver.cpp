#include <Arduino.h>
#include <driver/rmt.h>
#include <cstdio>
#include <cstring>
#include "Config.h"
#include "SharedTypes.h"
#include "MQTTHandler.h"
#include "ActuatorDriver.h"

static constexpr uint8_t       BUZZER_LEDC_CH    = 2;
static constexpr rmt_channel_t IR_RMT_CHANNEL    = RMT_CHANNEL_1; // CH0 dipakai neopixelWrite() (GPIO 48)
static constexpr size_t        IR_RMT_MAX_ITEMS  = 128;           // Cukup hingga 256 pulsa (Gree = 139 pulsa / 70 item)
static bool                    sIrRmtReady       = false;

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

static bool initIrTransmitter() {
    if (sIrRmtReady) return true;

    // Pastikan LED RGB (GPIO 48) sudah diinit lebih dulu agar mengambil RMT_CHANNEL_0,
    // sehingga IR TX (GPIO 12) memakai RMT_CHANNEL_1 + 2 blok memori (96 item) langsung via ESP-IDF.
    rmt_config_t cfg{};
    cfg.rmt_mode                       = RMT_MODE_TX;
    cfg.channel                        = IR_RMT_CHANNEL;
    cfg.gpio_num                       = static_cast<gpio_num_t>(PIN_IR_TX);
    cfg.clk_div                        = 80;              // 80 MHz APB / 80 = 1 MHz (1 us/tick)
    cfg.mem_block_num                  = 2;               // 2 * 48 = 96 item (Gree 139 pulsa = 70 item)
    cfg.flags                          = 0;
    cfg.tx_config.carrier_freq_hz      = IR_CARRIER_HZ;   // 38000 Hz langsung dihitung oleh ESP-IDF
    cfg.tx_config.carrier_level        = RMT_CARRIER_LEVEL_HIGH;
    cfg.tx_config.idle_level           = RMT_IDLE_LEVEL_LOW;
    cfg.tx_config.carrier_duty_percent = 33;
    cfg.tx_config.carrier_en           = true;
    cfg.tx_config.loop_en              = false;
    cfg.tx_config.idle_output_en       = true;

    esp_err_t err = rmt_config(&cfg);
    if (err != ESP_OK) {
        Serial.printf("[Actuator] ERROR: rmt_config gagal (err=%d) pada GPIO %d!\n", static_cast<int>(err), PIN_IR_TX);
        return false;
    }

    err = rmt_driver_install(IR_RMT_CHANNEL, 0, 0);
    if (err != ESP_OK) {
        Serial.printf("[Actuator] ERROR: rmt_driver_install gagal (err=%d)!\n", static_cast<int>(err));
        return false;
    }

    sIrRmtReady = true;
    Serial.printf("[Actuator] IR TX Native RMT siap (CH=%d, GPIO=%d, 1 us/tick, carrier=%lu Hz duty 33%%).\n",
                  static_cast<int>(IR_RMT_CHANNEL), PIN_IR_TX, static_cast<unsigned long>(IR_CARRIER_HZ));
    return true;
}

static void sendIrRaw38kHz(const uint16_t* timingsUs, size_t len) {
    if (timingsUs == nullptr || len == 0) return;
    if (!sIrRmtReady && !initIrTransmitter()) return;

    static rmt_item32_t items[IR_RMT_MAX_ITEMS];
    size_t itemCount = (len + 1U) / 2U;
    if (itemCount > IR_RMT_MAX_ITEMS) {
        Serial.printf("[Actuator] WARNING: Pulsa IR (%u) melebihi kapasitas RMT, dipotong ke %u item.\n",
                      static_cast<unsigned>(len), static_cast<unsigned>(IR_RMT_MAX_ITEMS));
        itemCount = IR_RMT_MAX_ITEMS;
    }

    for (size_t idx = 0; idx < itemCount; ++idx) {
        size_t markIdx  = idx * 2U;
        size_t spaceIdx = markIdx + 1U;

        uint32_t markUs  = timingsUs[markIdx];
        uint32_t spaceUs = (spaceIdx < len) ? timingsUs[spaceIdx] : 0U;

        // Batas 15-bit per field duration RMT = 32767 us
        if (markUs > 32767U)  markUs  = 32767U;
        if (spaceUs > 32767U) spaceUs = 32767U;

        items[idx].level0    = 1;
        items[idx].duration0 = markUs;
        items[idx].level1    = 0;
        items[idx].duration1 = spaceUs;
    }

    esp_err_t err = rmt_write_items(IR_RMT_CHANNEL, items, itemCount, true);
    if (err != ESP_OK) {
        Serial.printf("[Actuator] ERROR: rmt_write_items gagal (err=%d)!\n", static_cast<int>(err));
    }
}

static void sendIrCameraTest1s() {
    if (!sIrRmtReady && !initIrTransmitter()) return;
    // Pancarkan carrier 38 kHz terus-menerus selama 1 detik (20 x 50 ms) agar mudah dilihat kamera HP
    static rmt_item32_t testItems[20];
    for (size_t i = 0; i < 20; ++i) {
        testItems[i].level0    = 1;
        testItems[i].duration0 = 25000;
        testItems[i].level1    = 1;
        testItems[i].duration1 = 25000;
    }
    Serial.printf("[Actuator] TES KAMERA IR: memancarkan carrier 38 kHz di GPIO %d selama 1 detik...\n", PIN_IR_TX);
    rmt_write_items(IR_RMT_CHANNEL, testItems, 20, true);
    Serial.println("[Actuator] TES KAMERA IR selesai.");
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

    // Inisialisasi LED RGB (GPIO 48 -> RMT_CHANNEL_0) LEBIH DULU sebelum IR TX (GPIO 12 -> RMT_CHANNEL_1..2)
    setStatusRgb(0, 0, 0);

    // Inisialisasi IR Transmitter KY-005 (Hardware RMT 38 kHz bebas jitter FreeRTOS)
    initIrTransmitter();

    ActuatorCmd cmd{};
    for (;;) {
        if (xQueueReceive(qCmdToActuator, &cmd, pdMS_TO_TICKS(1000)) == pdTRUE) {
            if (strcmp(cmd.target, "buzzer") == 0) {
                handleBuzzerPattern(cmd.action);
                continue;
            }
            if (strcmp(cmd.target, "ir_test") == 0) {
                sendIrCameraTest1s();
                continue;
            }

            bool turnOn = (strcmp(cmd.action, "turn_on") == 0);
            bool handled = false;
            char detailBuf[16] = {};
            const char* feedbackDetail = nullptr;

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
                        snprintf(detailBuf, sizeof(detailBuf), "%uC", t);
                        feedbackDetail = detailBuf;
                        Serial.printf("[Actuator] AC IR ON -> Target suhu %u C\n", t);
                    } else {
                        sendIrRaw38kHz(IR_RAW_AC_OFF, sizeof(IR_RAW_AC_OFF) / sizeof(IR_RAW_AC_OFF[0]));
                        Serial.println("[Actuator] AC IR OFF");
                    }
                    currentActuators.acOn = turnOn;
                    handled = true;
                }
                xSemaphoreGive(mtxActuator);
            }

            if (handled) {
                Serial.printf("[Actuator] EKSEKUSI -> Target: %s | Action: %s\n", cmd.target, cmd.action);
                publishTypedFeedback("command_executed", cmd.target, cmd.action, feedbackDetail);
            } else {
                Serial.printf("[Actuator] Target tidak dikenal: %s\n", cmd.target);
            }
        }
    }
}
