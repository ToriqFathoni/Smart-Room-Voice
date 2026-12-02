#include <Arduino.h>

// =====================================================================
// ALAT PEREKAM SINYAL REMOTE IR AC / KIPAS (KY-022 -> GPIO 15)
// Upload perintah:  pio run -e ir-capture -t upload
// Buka Serial Monitor (115200), arahkan remote AC ke sensor KY-022,
// lalu tekan tombol ON / OFF dan salin array C++ yang tercetak ke include/Config.h!
// =====================================================================
#define PIN_IR_RX       15
#define MAX_PULSES      450
#define FRAME_GAP_US    25000UL   // Jeda sunyi > 25 ms menandakan akhir paket IR AC

static volatile uint16_t sPulses[MAX_PULSES];
static volatile uint16_t sPulseCount = 0;
static volatile uint32_t sLastEdgeUs = 0;

void IRAM_ATTR onIrEdge() {
    uint32_t now = micros();
    uint32_t diff = now - sLastEdgeUs;
    sLastEdgeUs = now;

    if (sPulseCount == 0) {
        // Abaikan jeda sunyi panjang sebelum sinyal pertama dimulai (KY-022 aktif LOW saat ada carrier)
        if (digitalRead(PIN_IR_RX) == LOW) {
            sPulseCount = 1; // tandai awal mark pertama
        }
        return;
    }

    if (diff > 65000UL) diff = 65000UL;
    if (sPulseCount <= MAX_PULSES) {
        sPulses[sPulseCount - 1] = static_cast<uint16_t>(diff);
        sPulseCount++;
    }
}

void setup() {
    Serial.begin(115200);
    delay(400);
    pinMode(PIN_IR_RX, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PIN_IR_RX), onIrEdge, CHANGE);

    Serial.println("\n=======================================================");
    Serial.println("  IR Remote Raw Capture Tool (Sensor KY-022 di GPIO 15)");
    Serial.println("  Arahkan remote AC/Kipas lalu tekan tombol ON atau OFF");
    Serial.println("=======================================================\n");
}

void loop() {
    if (sPulseCount > 1) {
        uint32_t idleUs = micros() - sLastEdgeUs;
        if (idleUs > FRAME_GAP_US) {
            noInterrupts();
            uint16_t count = sPulseCount - 1;
            uint16_t localBuf[MAX_PULSES];
            for (uint16_t i = 0; i < count && i < MAX_PULSES; ++i) {
                localBuf[i] = sPulses[i];
            }
            sPulseCount = 0;
            interrupts();

            if (count >= 16) {
                Serial.printf("// Tertangkap %u pulsa IR! Salin ke include/Config.h:\n", count);
                Serial.println("static const uint16_t IR_RAW_AC_ON[] = {");
                Serial.print("    ");
                for (uint16_t i = 0; i < count; ++i) {
                    Serial.printf("%u%s", localBuf[i], (i + 1 < count) ? ", " : "");
                    if ((i + 1) % 12 == 0 && (i + 1) < count) Serial.print("\n    ");
                }
                Serial.println("\n};\n");
            }
        }
    }
    delay(10);
}
