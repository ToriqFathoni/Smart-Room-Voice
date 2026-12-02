// FUNCTION NODE: ESP32 Feedback   (Outputs: 2)
// Masukan topic room/status/feedback. Mendukung format kontrak & format firmware ESP32-S3 Orang 1:
//   Kontrak  : {"type":"rule_executed","target":"lampu","action":"turn_off","detail":"room_empty_sec >= 60"}
//   Firmware : {"status":"rule_triggered","detail":"rule_fired:lampu->turn_off","uptime_ms":65000}
//   Error/dll: {"type":"error","detail":"..."} atau {"status":"error","detail":"..."} atau teks biasa
// 0: ke History | 1: ke Blynk logEvent (hanya untuk rule_executed / rule_triggered)
let p = msg.payload;
if (typeof p !== "object" || p === null) p = { type: "info", detail: String(p) };
const type = String(p.type || p.status || "info").toLowerCase();

const isRuleExec = type === "rule_executed" || type === "rule_triggered";
const isError    = type === "error" || type === "rejected";

const targetAction = [p.target, p.action].filter(Boolean).join(" -> ");
const ringkas = targetAction
    ? targetAction + (p.detail ? " (" + p.detail + ")" : "")
    : (p.detail ? String(p.detail) : type);

let hasil = "ESP32";
if (isRuleExec) hasil = "RULE JALAN";
else if (isError) hasil = "ESP32 ERROR";

const out1 = {
    entry: {
        sumber: "esp32",
        transkrip: "",
        hasil: hasil,
        detail: ringkas || type,
        topic: "room/status/feedback",
        target: p.target || null,
        action: p.action || null,
        json: JSON.stringify(p)
    }
};
const out2 = isRuleExec ? { blynkDesc: ringkas || "Rule tereksekusi" } : null;
return [out1, out2];
