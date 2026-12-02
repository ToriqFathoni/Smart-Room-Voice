#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <cstring>
#include <cstdlib>
#include <cctype>
#include "Config.h"
#include "SharedTypes.h"
#include "MQTTHandler.h"

struct FeedbackItem {
    char type[24];
    char status[24];
    char target[16];
    char action[16];
    char detail[80];
};

static WiFiClient wifiClient;
static PubSubClient mqttClient(wifiClient);
static QueueHandle_t qFeedback = nullptr;

static const char* TOPIC_CMD_NOW        = "room/command/now";
static const char* TOPIC_RULES_NEW      = "room/rules/new";
static const char* TOPIC_RULES_CLEAR    = "room/rules/clear";
static const char* TOPIC_ALERT_REJECTED = "room/alert/rejected";
static const char* TOPIC_TELEMETRY      = "room/status/telemetry";
static const char* TOPIC_FEEDBACK       = "room/status/feedback";

static void copyStr(char* dst, size_t dstSize, const char* src) {
    if (dstSize == 0) return;
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    strncpy(dst, src, dstSize - 1);
    dst[dstSize - 1] = '\0';
}

static void normalizeTarget(char* dst, size_t dstSize, const char* raw) {
    char tmp[16];
    copyStr(tmp, sizeof(tmp), raw);
    for (size_t i = 0; tmp[i]; ++i) tmp[i] = static_cast<char>(tolower(static_cast<unsigned char>(tmp[i])));
    if (strcmp(tmp, "lamp") == 0) copyStr(dst, dstSize, "lampu");
    else if (strcmp(tmp, "fan") == 0) copyStr(dst, dstSize, "kipas");
    else copyStr(dst, dstSize, tmp);
}

static void normalizeAction(char* dst, size_t dstSize, const char* raw) {
    char tmp[16];
    copyStr(tmp, sizeof(tmp), raw);
    for (size_t i = 0; tmp[i]; ++i) tmp[i] = static_cast<char>(tolower(static_cast<unsigned char>(tmp[i])));
    if (strcmp(tmp, "on") == 0) copyStr(dst, dstSize, "turn_on");
    else if (strcmp(tmp, "off") == 0) copyStr(dst, dstSize, "turn_off");
    else copyStr(dst, dstSize, tmp);
}

static bool isWhitelistedTarget(const char* t) {
    return strcmp(t, "lampu") == 0 || strcmp(t, "kipas") == 0 || strcmp(t, "ac") == 0;
}

static bool isWhitelistedAction(const char* a) {
    return strcmp(a, "turn_on") == 0 || strcmp(a, "turn_off") == 0;
}

void publishFeedback(const char* status, const char* detail) {
    if (qFeedback == nullptr) return;
    FeedbackItem item{};
    copyStr(item.type, sizeof(item.type), status != nullptr ? status : "info");
    copyStr(item.status, sizeof(item.status), status != nullptr ? status : "unknown");
    copyStr(item.detail, sizeof(item.detail), detail != nullptr ? detail : "");
    xQueueSend(qFeedback, &item, pdMS_TO_TICKS(20));
}

void publishTypedFeedback(const char* type, const char* target, const char* action, const char* detail) {
    if (qFeedback == nullptr) return;
    FeedbackItem item{};
    copyStr(item.type, sizeof(item.type), type != nullptr ? type : "info");
    copyStr(item.status, sizeof(item.status), strcmp(item.type, "rule_executed") == 0 ? "rule_triggered" : item.type);
    copyStr(item.target, sizeof(item.target), target != nullptr ? target : "");
    copyStr(item.action, sizeof(item.action), action != nullptr ? action : "");
    copyStr(item.detail, sizeof(item.detail), detail != nullptr ? detail : "");
    xQueueSend(qFeedback, &item, pdMS_TO_TICKS(20));
}

static void flushFeedbackQueue() {
    if (qFeedback == nullptr || !mqttClient.connected()) return;
    FeedbackItem item{};
    while (xQueueReceive(qFeedback, &item, 0) == pdTRUE) {
        JsonDocument doc;
        doc["type"] = item.type;
        doc["status"] = item.status;
        if (item.target[0] != '\0') doc["target"] = item.target;
        if (item.action[0] != '\0') doc["action"] = item.action;
        doc["detail"] = item.detail;
        doc["uptime_ms"] = millis();
        char payload[320];
        serializeJson(doc, payload, sizeof(payload));
        mqttClient.publish(TOPIC_FEEDBACK, payload);
    }
}

static void handleCommandNow(const uint8_t* payload, unsigned int length) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload, length);
    if (err) {
        publishFeedback("error", "invalid_command_json");
        return;
    }
    ActuatorCmd cmd{};
    normalizeTarget(cmd.target, sizeof(cmd.target), doc["target"] | "");
    normalizeAction(cmd.action, sizeof(cmd.action), doc["action"] | "");
    int reqTemp = doc["ac_temp"] | 0;
    if (reqTemp >= 16 && reqTemp <= 30) {
        cmd.acTemp = static_cast<uint8_t>(reqTemp);
    }

    if (!isWhitelistedTarget(cmd.target) || !isWhitelistedAction(cmd.action)) {
        publishFeedback("error", "rejected_by_esp32_guard");
        ActuatorCmd alertCmd{"buzzer", "alert"};
        xQueueSend(qCmdToActuator, &alertCmd, pdMS_TO_TICKS(50));
        return;
    }
    if (xQueueSend(qCmdToActuator, &cmd, pdMS_TO_TICKS(100)) != pdTRUE) {
        publishFeedback("error", "command_queue_full");
    }
}

static void handleRulesNew(const uint8_t* payload, unsigned int length) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, payload, length);
    if (err) {
        publishFeedback("error", "invalid_rule_json");
        return;
    }
    RuleItem rule{};
    rule.active = true;
    rule.triggered = false;
    normalizeTarget(rule.target, sizeof(rule.target), doc["target"] | "");
    normalizeAction(rule.action, sizeof(rule.action), doc["action"] | "");
    copyStr(rule.triggerType, sizeof(rule.triggerType), doc["trigger_type"] | "");
    copyStr(rule.comparator, sizeof(rule.comparator), doc["comparator"] | "");
    rule.triggerValue = doc["trigger_value"] | 0.0f;

    if (!isWhitelistedTarget(rule.target) || !isWhitelistedAction(rule.action) ||
        rule.triggerType[0] == '\0' || rule.comparator[0] == '\0') {
        publishFeedback("error", "incomplete_or_illegal_rule");
        return;
    }
    if (xQueueSend(qRuleToEngine, &rule, pdMS_TO_TICKS(100)) == pdTRUE) {
        publishFeedback("ok", "rule_queued");
    } else {
        publishFeedback("error", "rule_queue_full");
    }
}

static void handleRulesClear() {
    if (xSemaphoreTake(mtxRules, pdMS_TO_TICKS(100)) == pdTRUE) {
        for (int i = 0; i < 10; ++i) {
            activeRules[i].active = false;
            activeRules[i].triggered = false;
        }
        xSemaphoreGive(mtxRules);
        Serial.println("[MQTT] Seluruh rule aktif dihapus (room/rules/clear).");
        publishFeedback("ok", "rules_cleared");
    } else {
        publishFeedback("error", "rules_mutex_timeout");
    }
}

static void handleAlertRejected(const uint8_t* payload, unsigned int length) {
    JsonDocument doc;
    deserializeJson(doc, payload, length);
    const char* reason = doc["reason"] | "rejected_by_validator";
    const char* transcript = doc["transcript"] | "";
    Serial.printf("[SECURITY ALERT] Perintah ditolak Node-RED: \"%s\" -> %s\n", transcript, reason);

    ActuatorCmd buzCmd{};
    copyStr(buzCmd.target, sizeof(buzCmd.target), "buzzer");
    copyStr(buzCmd.action, sizeof(buzCmd.action), "alert");
    xQueueSend(qCmdToActuator, &buzCmd, pdMS_TO_TICKS(100));
}

static void onMqttMessage(char* topic, uint8_t* payload, unsigned int length) {
    if (strcmp(topic, TOPIC_CMD_NOW) == 0) {
        handleCommandNow(payload, length);
    } else if (strcmp(topic, TOPIC_RULES_NEW) == 0) {
        handleRulesNew(payload, length);
    } else if (strcmp(topic, TOPIC_RULES_CLEAR) == 0) {
        handleRulesClear();
    } else if (strcmp(topic, TOPIC_ALERT_REJECTED) == 0) {
        handleAlertRejected(payload, length);
    }
}

static bool connectMqtt() {
    char clientId[32];
    uint64_t chipId = ESP.getEfuseMac();
    snprintf(clientId, sizeof(clientId), "esp32s3-%04X", static_cast<uint16_t>(chipId & 0xFFFF));

    bool connected = false;
    if (strlen(MQTT_USER) > 0) {
        connected = mqttClient.connect(clientId, MQTT_USER, MQTT_PASS);
    } else {
        connected = mqttClient.connect(clientId);
    }

    if (connected) {
        Serial.printf("[MQTT] Terhubung ke broker %s:%d sebagai %s\n", MQTT_BROKER, MQTT_PORT, clientId);
        mqttClient.subscribe(TOPIC_CMD_NOW, 1);
        mqttClient.subscribe(TOPIC_RULES_NEW, 1);
        mqttClient.subscribe(TOPIC_RULES_CLEAR, 1);
        mqttClient.subscribe(TOPIC_ALERT_REJECTED, 1);
        publishFeedback("online", "esp32s3_connected");
        flushFeedbackQueue();
    }
    return connected;
}

static void publishTelemetry() {
    if (!mqttClient.connected()) return;

    if (xSemaphoreTake(mtxRules, pdMS_TO_TICKS(100)) != pdTRUE) return;
    if (xSemaphoreTake(mtxSensor, pdMS_TO_TICKS(100)) != pdTRUE) {
        xSemaphoreGive(mtxRules);
        return;
    }
    if (xSemaphoreTake(mtxActuator, pdMS_TO_TICKS(100)) != pdTRUE) {
        xSemaphoreGive(mtxSensor);
        xSemaphoreGive(mtxRules);
        return;
    }

    int activeRuleCount = 0;
    for (int i = 0; i < 10; ++i) {
        if (activeRules[i].active) activeRuleCount++;
    }
    SensorData snapSensor = currentSensor;
    ActuatorState snapAct = currentActuators;

    xSemaphoreGive(mtxActuator);
    xSemaphoreGive(mtxSensor);
    xSemaphoreGive(mtxRules);

    JsonDocument doc;
    // Field kontrak ringkas (Orang 4 Dashboard) & field detail firmware (Orang 1)
    if (snapSensor.isValid) {
        doc["temp"]   = snapSensor.tempC;
        doc["temp_c"] = snapSensor.tempC;
        doc["hum"]    = snapSensor.humPct;
        doc["hum_pct"] = snapSensor.humPct;
        doc["pir"]    = snapSensor.pirMotion ? 1 : 0;
        doc["pir_motion"] = snapSensor.pirMotion;
    }
    doc["lampu"]        = snapAct.lampuOn ? 1 : 0;
    doc["kipas"]        = snapAct.kipasOn ? 1 : 0;
    doc["ac"]           = snapAct.acOn ? 1 : 0;
    doc["ac_temp"]      = snapAct.acTemp;
    doc["rules"]        = activeRuleCount;
    doc["active_rules"] = activeRuleCount;
    doc["is_valid"]     = snapSensor.isValid;
    doc["last_motion_ms"] = snapSensor.lastMotionMs;
    doc["uptime_ms"]    = millis();

    char payload[384];
    serializeJson(doc, payload, sizeof(payload));
    mqttClient.publish(TOPIC_TELEMETRY, payload);
}

static void processAudioQueue() {
    AudioBufferMsg audioMsg{};
    while (xQueueReceive(qAudioToNet, &audioMsg, 0) == pdTRUE) {
        if (audioMsg.wavPtr != nullptr) {
            if (audioMsg.wavLen > 0 && WiFi.status() == WL_CONNECTED) {
                Serial.printf("[HTTP] Mengunggah audio WAV (%u byte) ke %s ...\n",
                              static_cast<unsigned>(audioMsg.wavLen), NODE_RED_VOICE_URL);
                HTTPClient http;
                http.setTimeout(HTTP_VOICE_TIMEOUT_MS);
                if (http.begin(NODE_RED_VOICE_URL)) {
                    http.addHeader("Content-Type", "audio/wav");
                    int httpCode = http.POST(audioMsg.wavPtr, audioMsg.wavLen);
                    String resp = http.getString();
                    Serial.printf("[HTTP] Respons %d: %s\n", httpCode, resp.c_str());

                    if (httpCode >= 200 && httpCode < 300) {
                        if (resp.indexOf("\"IGNORED\"") >= 0) {
                            Serial.printf("[Voice] Diabaikan (tanpa kata kunci \"%s\"). Kembali mendengarkan...\n",
                                          WAKE_WORD_PHRASE);
                        } else {
                            publishFeedback("ok", "voice_accepted");
                            ActuatorCmd ackCmd{"buzzer", "ack"};
                            xQueueSend(qCmdToActuator, &ackCmd, pdMS_TO_TICKS(50));
                        }
                    } else if (httpCode == 422) {
                        // Jika MQTT sedang terputus, bunyikan buzzer langsung dari respons HTTP 422
                        if (!mqttClient.connected()) {
                            ActuatorCmd rejCmd{"buzzer", "alert"};
                            xQueueSend(qCmdToActuator, &rejCmd, pdMS_TO_TICKS(50));
                        }
                    } else {
                        publishFeedback("error", "voice_upload_failed");
                    }
                    http.end();
                } else {
                    publishFeedback("error", "http_begin_failed");
                }
            } else {
                Serial.println("[HTTP] Gagal upload WAV: WiFi belum terhubung!");
                publishFeedback("error", "wifi_disconnected");
            }
            free(audioMsg.wavPtr);
            audioMsg.wavPtr = nullptr;
        }
    }
}

void Task_MQTTHandler(void* pvParameters) {
    (void)pvParameters;

    if (qFeedback == nullptr) {
        qFeedback = xQueueCreate(16, sizeof(FeedbackItem));
    }

    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    Serial.printf("[WiFi] Menghubungkan ke SSID: %s ...\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    mqttClient.setBufferSize(1024);
    mqttClient.setKeepAlive(30);
    mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
    mqttClient.setCallback(onMqttMessage);

    bool wifiLogged = false;
    uint32_t lastWifiCheckMs = 0;
    uint32_t lastMqttAttemptMs = 0;
    uint32_t lastTelemetryMs = 0;

    for (;;) {
        uint32_t now = millis();
        if (WiFi.status() != WL_CONNECTED) {
            wifiLogged = false;
            if (now - lastWifiCheckMs >= 10000) {
                lastWifiCheckMs = now;
                WiFi.reconnect();
            }
        } else {
            if (!wifiLogged) {
                wifiLogged = true;
                Serial.printf("[WiFi] Terhubung! IP ESP32-S3: %s\n", WiFi.localIP().toString().c_str());
            }
            if (!mqttClient.connected()) {
                if (now - lastMqttAttemptMs >= 5000) {
                    lastMqttAttemptMs = now;
                    connectMqtt();
                }
            } else {
                mqttClient.loop();
                flushFeedbackQueue();
                if (now - lastTelemetryMs >= TELEMETRY_INTERVAL_MS) {
                    lastTelemetryMs = now;
                    publishTelemetry();
                }
            }
        }
        processAudioQueue();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
