// FUNCTION NODE: Telemetry Split   (Outputs: 5)
// Masukan topic room/status/telemetry. Mendukung format ringkas & format firmware ESP32-S3 Orang 1:
//   Ringkas  : {"temp":28.5,"hum":60,"pir":1,"lampu":1,"kipas":0,"ac":0,"rules":2}
//   Firmware : {"temp_c":27.5,"hum_pct":62.0,"pir_motion":false,"active_rules":2,"is_valid":true,"uptime_ms":30045}
// 0: gauge suhu | 1: gauge kelembapan | 2: teks PIR | 3: teks aktuator | 4: teks jumlah rule
const t = msg.payload;
if (!t || typeof t !== "object") return null;
flow.set("lastTelemetryAt", Date.now());

const on  = v => v === 1 || v === true || v === "1" || String(v).toLowerCase() === "on";
const num = v => (v !== null && v !== undefined && v !== "" && Number.isFinite(+v)) ? +v : null;

const tempVal  = t.temp !== undefined ? t.temp : t.temp_c;
const humVal   = t.hum !== undefined ? t.hum : t.hum_pct;
const pirVal   = t.pir !== undefined ? t.pir : t.pir_motion;
const rulesVal = t.rules !== undefined ? t.rules : t.active_rules;
const lampuVal = t.lampu !== undefined ? t.lampu : t.lamp;
const kipasVal = t.kipas !== undefined ? t.kipas : t.fan;
const hasAct   = lampuVal !== undefined || kipasVal !== undefined || t.ac !== undefined;

const out = [null, null, null, null, null];
if (num(tempVal) !== null) out[0] = { payload: num(tempVal) };
if (num(humVal)  !== null) out[1] = { payload: num(humVal) };
if (pirVal !== undefined)  out[2] = { payload: on(pirVal) ? "Ada gerakan" : "Tidak ada gerakan" };
out[3] = {
    payload: hasAct
        ? "Lampu: " + (on(lampuVal) ? "ON" : "OFF") + "  |  Kipas: " + (on(kipasVal) ? "ON" : "OFF") + "  |  AC: " + (on(t.ac) ? "ON" : "OFF")
        : "Lampu: -  |  Kipas: -  |  AC: -"
};
out[4] = { payload: rulesVal !== undefined ? String(rulesVal) : "-" };
return out;
