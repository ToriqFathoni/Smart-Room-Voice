#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <cstring>
#include <cstdlib>
#include "Config.h"
#include "SharedTypes.h"
#include "MQTTHandler.h"

struct FeedbackItem {
    char status[24];
    char detail[64];
};

static WiFiClient wifiClient;
static PubSubClient mqttClient(wifiClient);
static QueueHandle_t qFeedback = nullptr;

static const char* TOPIC_CMD_NOW = "room/command/now";
static const char* TOPIC_RULES_NEW = "room/rules/new";
static const char* TOPIC_RULES_CLEAR = "room/rules/clear";
static const char* TOPIC_TELEMETRY = "room/status/telemetry";
static const char* TOPIC_FEEDBACK = "room/status/feedback";

static void copyStr(char* dst, size_t dstSize, const char* src) {
    if (dstSize == 0) {
        return;
    }
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    strncpy(dst, src, dstSize - 1);
    dst[dstSize - 1] = '\0';
}

void publishFeedback(const char* status, const char* detail) {
    if (qFeedback == nullptr) {
        return;
    }
    FeedbackItem item{};
    copyStr(item.status, sizeof(item.status), status != nullptr ? status : "unknown");
    copyStr(item.detail, sizeof(item.detail), detail != nullptr ? detail : "");
    xQueueSend(qFeedback, &item, pdMS_TO_TICKS(20));
}

static void flushFeedbackQueue() {
    if (qFeedback == nullptr || !mqttClient.connected()) {
        return;
    }
    FeedbackItem item{};
    while (xQueueReceive(qFeedback, &item, 0) == pdTRUE) {
        JsonDocument doc;
        doc["status"] = item.status;
        doc["detail"] = item.detail;
        doc["uptime_ms"] = millis();
        char payload[256];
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
    copyStr(cmd.target, sizeof(cmd.target), doc["target"] | "");
    copyStr(cmd.action, sizeof(cmd.action), doc["action"] | "");
    if (cmd.target[0] == '\0' || cmd.action[0] == '\0') {
        publishFeedback("error", "missing_target_or_action");
        return;
    }
    if (xQueueSend(qCmdToActuator, &cmd, pdMS_TO_TICKS(100)) == pdTRUE) {
        publishFeedback("ok", "command_queued");
    } else {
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
    copyStr(rule.target, sizeof(rule.target), doc["target"] | "");
    copyStr(rule.action, sizeof(rule.action), doc["action"] | "");
    copyStr(rule.triggerType, sizeof(rule.triggerType), doc["trigger_type"] | "");
    copyStr(rule.comparator, sizeof(rule.comparator), doc["comparator"] | "");
    rule.triggerValue = doc["trigger_value"] | 0.0f;

    if (rule.target[0] == '\0' || rule.action[0] == '\0' || rule.triggerType[0] == '\0' || rule.comparator[0] == '\0') {
        publishFeedback("error", "incomplete_rule_fields");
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
        publishFeedback("ok", "rules_cleared");
    } else {
        publishFeedback("error", "rules_mutex_timeout");
    }
}

static void onMqttMessage(char* topic, uint8_t* payload, unsigned int length) {
    if (strcmp(topic, TOPIC_CMD_NOW) == 0) {
        handleCommandNow(payload, length);
    } else if (strcmp(topic, TOPIC_RULES_NEW) == 0) {
        handleRulesNew(payload, length);
    } else if (strcmp(topic, TOPIC_RULES_CLEAR) == 0) {
        handleRulesClear();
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
        mqttClient.subscribe(TOPIC_CMD_NOW);
        mqttClient.subscribe(TOPIC_RULES_NEW);
        mqttClient.subscribe(TOPIC_RULES_CLEAR);
        publishFeedback("online", "esp32s3_connected");
        flushFeedbackQueue();
    }
    return connected;
}

static void publishTelemetry() {
    if (!mqttClient.connected()) {
        return;
    }

    if (xSemaphoreTake(mtxRules, pdMS_TO_TICKS(100)) != pdTRUE) {
        return;
    }

    if (xSemaphoreTake(mtxSensor, pdMS_TO_TICKS(100)) != pdTRUE) {
        xSemaphoreGive(mtxRules);
        return;
    }

    int activeRuleCount = 0;
    for (int i = 0; i < 10; ++i) {
        if (activeRules[i].active) {
            activeRuleCount++;
        }
    }
    SensorData snapshot = currentSensor;

    xSemaphoreGive(mtxSensor);
    xSemaphoreGive(mtxRules);

    JsonDocument doc;
    doc["pir_motion"] = snapshot.pirMotion;
    doc["last_motion_ms"] = snapshot.lastMotionMs;
    doc["temp_c"] = snapshot.tempC;
    doc["hum_pct"] = snapshot.humPct;
    doc["is_valid"] = snapshot.isValid;
    doc["active_rules"] = activeRuleCount;
    doc["uptime_ms"] = millis();

    char payload[256];
    serializeJson(doc, payload, sizeof(payload));
    mqttClient.publish(TOPIC_TELEMETRY, payload);
}

static void processAudioQueue() {
    AudioBufferMsg audioMsg{};
    while (xQueueReceive(qAudioToNet, &audioMsg, 0) == pdTRUE) {
        if (audioMsg.wavPtr != nullptr) {
            if (audioMsg.wavLen > 0 && WiFi.status() == WL_CONNECTED) {
                HTTPClient http;
                http.setTimeout(8000);
                if (http.begin(NODE_RED_VOICE_URL)) {
                    http.addHeader("Content-Type", "audio/wav");
                    int httpCode = http.POST(audioMsg.wavPtr, audioMsg.wavLen);
                    if (httpCode >= 200 && httpCode < 300) {
                        publishFeedback("ok", "voice_uploaded");
                    } else {
                        publishFeedback("error", "voice_upload_failed");
                    }
                    http.end();
                } else {
                    publishFeedback("error", "http_begin_failed");
                }
            } else {
                publishFeedback("error", "wifi_disconnected_or_empty_wav");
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
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    mqttClient.setBufferSize(1024);
    mqttClient.setKeepAlive(30);
    mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
    mqttClient.setCallback(onMqttMessage);

    uint32_t lastWifiCheckMs = 0;
    uint32_t lastMqttAttemptMs = 0;
    uint32_t lastTelemetryMs = 0;

    for (;;) {
        uint32_t now = millis();
        if (WiFi.status() != WL_CONNECTED) {
            if (now - lastWifiCheckMs >= 10000) {
                lastWifiCheckMs = now;
                WiFi.reconnect();
            }
        } else {
            if (!mqttClient.connected()) {
                if (now - lastMqttAttemptMs >= 5000) {
                    lastMqttAttemptMs = now;
                    connectMqtt();
                }
            } else {
                mqttClient.loop();
                flushFeedbackQueue();
                if (now - lastTelemetryMs >= 10000) {
                    lastTelemetryMs = now;
                    publishTelemetry();
                }
            }
        }
        processAudioQueue();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
