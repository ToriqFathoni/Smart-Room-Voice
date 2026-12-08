#include <Arduino.h>
#include <WiFi.h>
#include <driver/i2s.h>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include "Config.h"
#include "SharedTypes.h"
#include "AudioPipeline.h"

static constexpr size_t PREROLL_SAMPLES = (static_cast<size_t>(AUDIO_SAMPLE_RATE) * AUDIO_PREROLL_MS) / 1000U;

static volatile bool sStopRecordFlag      = false;
static volatile bool sRecordingActive     = false;
static volatile bool sTriggeredByAutoWake = false;
static volatile bool sI2sReady            = false;
static volatile bool sI2sInitBusy         = false;
static portMUX_TYPE  sI2sInitMux          = portMUX_INITIALIZER_UNLOCKED;

// Ring buffer pre-roll (450 ms) agar suku kata awal "Woi" dari "Woi Suki" ikut terekam utuh!
static int16_t sPreRollBuf[PREROLL_SAMPLES];
static size_t  sPreRollWriteIdx = 0;
static size_t  sPreRollCount    = 0;

static void pushPreRollSample(int16_t sample) {
    sPreRollBuf[sPreRollWriteIdx] = sample;
    sPreRollWriteIdx = (sPreRollWriteIdx + 1U) % PREROLL_SAMPLES;
    if (sPreRollCount < PREROLL_SAMPLES) {
        sPreRollCount++;
    }
}

static size_t drainPreRollTo(int16_t* dst, size_t maxDstSamples) {
    size_t n = (sPreRollCount < maxDstSamples) ? sPreRollCount : maxDstSamples;
    size_t startIdx = (sPreRollWriteIdx + PREROLL_SAMPLES - n) % PREROLL_SAMPLES;
    for (size_t i = 0; i < n; ++i) {
        dst[i] = sPreRollBuf[(startIdx + i) % PREROLL_SAMPLES];
    }
    sPreRollCount = 0;
    sPreRollWriteIdx = 0;
    return n;
}

static void writeWavHeader(uint8_t* hdr, uint32_t pcmDataBytes, uint32_t sampleRate) {
    uint32_t riffSize = 36 + pcmDataBytes;
    uint32_t byteRate = sampleRate * 2; // 16-bit mono = 2 byte/sample
    uint16_t blockAlign = 2;
    uint16_t bitsPerSample = 16;
    uint16_t audioFormat = 1;           // PCM
    uint16_t numChannels = 1;           // Mono
    uint32_t fmtChunkSize = 16;

    memcpy(hdr + 0,  "RIFF", 4);
    memcpy(hdr + 4,  &riffSize, 4);
    memcpy(hdr + 8,  "WAVE", 4);
    memcpy(hdr + 12, "fmt ", 4);
    memcpy(hdr + 16, &fmtChunkSize, 4);
    memcpy(hdr + 20, &audioFormat, 2);
    memcpy(hdr + 22, &numChannels, 2);
    memcpy(hdr + 24, &sampleRate, 4);
    memcpy(hdr + 28, &byteRate, 4);
    memcpy(hdr + 32, &blockAlign, 2);
    memcpy(hdr + 34, &bitsPerSample, 2);
    memcpy(hdr + 36, "data", 4);
    memcpy(hdr + 40, &pcmDataBytes, 4);
}

static bool initI2sMicrophone() {
    for (;;) {
        portENTER_CRITICAL(&sI2sInitMux);
        if (sI2sReady) {
            portEXIT_CRITICAL(&sI2sInitMux);
            return true;
        }
        if (!sI2sInitBusy) {
            sI2sInitBusy = true;
            portEXIT_CRITICAL(&sI2sInitMux);
            break;
        }
        portEXIT_CRITICAL(&sI2sInitMux);
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    i2s_config_t i2sConfig = {};
    i2sConfig.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_RX);
    i2sConfig.sample_rate = AUDIO_SAMPLE_RATE;
    i2sConfig.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT; // INMP441 mengirim 24-bit dalam frame 32-bit
    i2sConfig.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;  // Pin L/R INMP441 -> GND
    i2sConfig.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    i2sConfig.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    i2sConfig.dma_buf_count = 8;
    i2sConfig.dma_buf_len = 256;
    i2sConfig.use_apll = false;
    i2sConfig.tx_desc_auto_clear = false;
    i2sConfig.fixed_mclk = 0;

    i2s_pin_config_t pinConfig = {};
    pinConfig.bck_io_num = PIN_I2S_SCK;
    pinConfig.ws_io_num = PIN_I2S_WS;
    pinConfig.data_out_num = I2S_PIN_NO_CHANGE;
    pinConfig.data_in_num = PIN_I2S_SD;

    bool ok = true;
    if (i2s_driver_install(I2S_NUM_0, &i2sConfig, 0, nullptr) != ESP_OK) {
        Serial.println("[Audio] ERROR: Gagal install driver I2S_NUM_0!");
        ok = false;
    } else if (i2s_set_pin(I2S_NUM_0, &pinConfig) != ESP_OK) {
        Serial.println("[Audio] ERROR: Gagal set pin I2S INMP441!");
        i2s_driver_uninstall(I2S_NUM_0);
        ok = false;
    } else {
        i2s_zero_dma_buffer(I2S_NUM_0);
    }

    portENTER_CRITICAL(&sI2sInitMux);
    sI2sReady    = ok;
    sI2sInitBusy = false;
    portEXIT_CRITICAL(&sI2sInitMux);

    if (ok) {
        Serial.printf("[Audio] Mic I2S INMP441 siap (SCK=%d, WS=%d, SD=%d, %d Hz).\n",
                      PIN_I2S_SCK, PIN_I2S_WS, PIN_I2S_SD, AUDIO_SAMPLE_RATE);
    }
    return ok;
}

static inline int16_t convertInmp441Sample(int32_t raw32) {
    int32_t scaled = raw32 >> AUDIO_GAIN_SHIFT;
    if (scaled > 32767) scaled = 32767;
    else if (scaled < -32768) scaled = -32768;
    return static_cast<int16_t>(scaled);
}

void vRecStopTimerCallback(TimerHandle_t xTimer) {
    (void)xTimer;
    sStopRecordFlag = true;
}

void Task_WakeWord(void* pvParameters) {
    (void)pvParameters;
    pinMode(PIN_PTT_BTN, INPUT_PULLUP);
    initI2sMicrophone();

    uint32_t lastTriggerMs = 0;
#if ENABLE_AUTO_VOICE_WAKE
    int32_t vadBuf[128];
    uint8_t hotFrames = 0;
    Serial.printf("[WakeWord] Mode selalu-dengar AKTIF (kata kunci: \"%s\", ambang RMS=%d).\n",
                  WAKE_WORD_PHRASE, VOICE_WAKE_RMS_THRESH);
#endif

    for (;;) {
        if (sRecordingActive) {
            vTaskDelay(pdMS_TO_TICKS(30));
            continue;
        }

        uint32_t now = millis();
        bool triggered = false;
        bool autoWake = false;

        // 1. Cadangan: Tombol Push-to-Talk (aktif LOW ke GND)
        if (digitalRead(PIN_PTT_BTN) == LOW && (now - lastTriggerMs > 800)) {
            vTaskDelay(pdMS_TO_TICKS(30));
            if (digitalRead(PIN_PTT_BTN) == LOW) {
                Serial.println("[WakeWord] Tombol Push-to-Talk ditekan!");
                triggered = true;
            }
        }

        // 2. Cadangan: Trigger via Serial Monitor ('r' = rekam suara, 'i' = tes IR 1 detik di GPIO 12)
        while (Serial.available() > 0) {
            char ch = static_cast<char>(Serial.read());
            if ((ch == 'r' || ch == 'R') && (now - lastTriggerMs > 800)) {
                Serial.println("[WakeWord] Trigger rekam suara via Serial Monitor!");
                triggered = true;
            } else if (ch == 'i' || ch == 'I') {
                ActuatorCmd irTestCmd{};
                strncpy(irTestCmd.target, "ir_test", sizeof(irTestCmd.target) - 1);
                strncpy(irTestCmd.action, "pulse_1s", sizeof(irTestCmd.action) - 1);
                xQueueSend(qCmdToActuator, &irTestCmd, pdMS_TO_TICKS(50));
            }
        }

#if ENABLE_AUTO_VOICE_WAKE
        // 3. Mode selalu-dengar kontinu: tunggu Wi-Fi terhubung & 2 detik stabil setelah boot,
        //    hapus DC offset sebelum hitung RMS supaya mic INMP441 tidak kepicu noise konstan
        if (!triggered && sI2sReady) {
            size_t bytesRead = 0;
            if (i2s_read(I2S_NUM_0, vadBuf, sizeof(vadBuf), &bytesRead, pdMS_TO_TICKS(25)) == ESP_OK && bytesRead > 0) {
                size_t n = bytesRead / sizeof(int32_t);
                int64_t sumRaw = 0;
                for (size_t i = 0; i < n; ++i) {
                    sumRaw += convertInmp441Sample(vadBuf[i]);
                }
                int32_t dcMean = static_cast<int32_t>(sumRaw / static_cast<int64_t>(n));
                uint64_t sumSq = 0;
                for (size_t i = 0; i < n; ++i) {
                    int32_t ac = static_cast<int32_t>(convertInmp441Sample(vadBuf[i])) - dcMean;
                    if (ac > 32767) ac = 32767;
                    else if (ac < -32768) ac = -32768;
                    int16_t cleanSample = static_cast<int16_t>(ac);
                    pushPreRollSample(cleanSample);
                    sumSq += static_cast<uint64_t>(ac * ac);
                }
                if (WiFi.status() == WL_CONNECTED && now > 2500 && (now - lastTriggerMs > 2000)) {
                    float rms = sqrtf(static_cast<float>(sumSq) / static_cast<float>(n));
                    if (rms >= VOICE_WAKE_RMS_THRESH) {
                        hotFrames++;
                        if (hotFrames >= 2) {
                            hotFrames = 0;
                            Serial.printf("[WakeWord] Suara terdeteksi (AC-RMS=%.0f) -> merekam & mengecek \"%s\"...\n",
                                          rms, WAKE_WORD_PHRASE);
                            triggered = true;
                            autoWake = true;
                        }
                    } else {
                        hotFrames = 0;
                    }
                }
            }
        }
#endif

        if (triggered) {
            lastTriggerMs = millis();
            sTriggeredByAutoWake = autoWake;
            sRecordingActive = true;
            xSemaphoreGive(semWakeDetected);
        } else {
            vTaskDelay(pdMS_TO_TICKS(5));
        }
    }
}

void Task_AudioCapture(void* pvParameters) {
    (void)pvParameters;
    initI2sMicrophone();

    const size_t maxSamples   = (static_cast<size_t>(AUDIO_SAMPLE_RATE) * VOICE_RECORD_MS) / 1000U;
    const size_t maxPcmBytes  = maxSamples * sizeof(int16_t);
    const size_t wavAllocSize = 44U + maxPcmBytes;

    int32_t dmaChunk[256];

    for (;;) {
        if (xSemaphoreTake(semWakeDetected, portMAX_DELAY) == pdTRUE) {
            if (!sI2sReady && !initI2sMicrophone()) {
                sRecordingActive = false;
                continue;
            }

            uint8_t* wavBuf = static_cast<uint8_t*>(psramFound() ? ps_malloc(wavAllocSize) : malloc(wavAllocSize));
            if (wavBuf == nullptr) {
                Serial.printf("[Audio] ERROR: Gagal alokasi buffer WAV %u byte di PSRAM!\n",
                              static_cast<unsigned>(wavAllocSize));
                sRecordingActive = false;
                continue;
            }

            int16_t* pcmOut = reinterpret_cast<int16_t*>(wavBuf + 44);
            size_t samplesWritten = 0;
            bool isAuto = sTriggeredByAutoWake;

            if (isAuto) {
                // Mode selalu-dengar: LED biru senyap + salin pre-roll 450ms agar kata "Woi" utuh!
                ActuatorCmd ledOn{"buzzer", "rec_led_on"};
                xQueueSend(qCmdToActuator, &ledOn, pdMS_TO_TICKS(10));
                samplesWritten = drainPreRollTo(pcmOut, maxSamples);
            } else {
                // Mode manual (tombol PTT / Serial): beep pendek + buang sisa suara beep
                ActuatorCmd startSig{"buzzer", "rec_start"};
                xQueueSend(qCmdToActuator, &startSig, pdMS_TO_TICKS(30));
                vTaskDelay(pdMS_TO_TICKS(90));
                size_t dummyBytes = 0;
                for (int f = 0; f < 3; ++f) {
                    i2s_read(I2S_NUM_0, dmaChunk, sizeof(dmaChunk), &dummyBytes, pdMS_TO_TICKS(10));
                }
                sPreRollCount = 0;
            }

            uint32_t remainMs = isAuto
                ? (VOICE_RECORD_MS > AUDIO_PREROLL_MS ? (VOICE_RECORD_MS - AUDIO_PREROLL_MS) : 6000)
                : VOICE_RECORD_MS;

            sStopRecordFlag = false;
            xTimerChangePeriod(tmrRecStop, pdMS_TO_TICKS(remainMs), pdMS_TO_TICKS(50));
            xTimerStart(tmrRecStop, pdMS_TO_TICKS(50));

            uint32_t recStartMs  = millis();
            uint32_t lastVoiceMs = recStartMs;
            bool stoppedBySilence = false;

            while (!sStopRecordFlag && samplesWritten < maxSamples) {
                size_t bytesRead = 0;
                esp_err_t res = i2s_read(I2S_NUM_0, dmaChunk, sizeof(dmaChunk), &bytesRead, pdMS_TO_TICKS(60));
                if (res == ESP_OK && bytesRead > 0) {
                    size_t count = bytesRead / sizeof(int32_t);
                    int64_t sumRaw = 0;
                    for (size_t i = 0; i < count; ++i) sumRaw += convertInmp441Sample(dmaChunk[i]);
                    int32_t dcMean = static_cast<int32_t>(sumRaw / static_cast<int64_t>(count));

                    uint64_t sumSq = 0;
                    for (size_t i = 0; i < count && samplesWritten < maxSamples; ++i) {
                        int32_t ac = static_cast<int32_t>(convertInmp441Sample(dmaChunk[i])) - dcMean;
                        if (ac > 32767) ac = 32767;
                        else if (ac < -32768) ac = -32768;
                        pcmOut[samplesWritten++] = static_cast<int16_t>(ac);
                        sumSq += static_cast<uint64_t>(ac * ac);
                    }

                    uint32_t nowMs = millis();
                    float chunkRms = sqrtf(static_cast<float>(sumSq) / static_cast<float>(count));
                    if (chunkRms >= VOICE_SILENCE_RMS_THRESH) {
                        lastVoiceMs = nowMs;
                    }
                    if ((nowMs - recStartMs) >= VOICE_MIN_RECORD_MS &&
                        (nowMs - lastVoiceMs) >= VOICE_SILENCE_STOP_MS) {
                        stoppedBySilence = true;
                        break;
                    }
                }
            }
            xTimerStop(tmrRecStop, 0);

            uint32_t actualPcmBytes = static_cast<uint32_t>(samplesWritten * sizeof(int16_t));
            size_t totalWavBytes = 44U + actualPcmBytes;
            writeWavHeader(wavBuf, actualPcmBytes, AUDIO_SAMPLE_RATE);

            Serial.printf("[Audio] Rekaman selesai (%u ms, %s, %u byte WAV). Mengirim ke Node-RED...\n",
                          static_cast<unsigned>(millis() - recStartMs + (isAuto ? AUDIO_PREROLL_MS : 0)),
                          stoppedBySilence ? "auto-stop hening" : "batas maks",
                          static_cast<unsigned>(totalWavBytes));

            ActuatorCmd doneSig{};
            strcpy(doneSig.target, "buzzer");
            strcpy(doneSig.action, isAuto ? "rec_led_off" : "rec_done");
            xQueueSend(qCmdToActuator, &doneSig, pdMS_TO_TICKS(20));

            AudioBufferMsg msg{wavBuf, totalWavBytes};
            if (xQueueSend(qAudioToNet, &msg, pdMS_TO_TICKS(200)) != pdTRUE) {
                Serial.println("[Audio] WARNING: qAudioToNet penuh, membebaskan buffer PSRAM.");
                free(wavBuf);
            }

            sRecordingActive = false;
        }
    }
}
