// FUNCTION NODE: Validator Skema & Whitelist   (Outputs: 2)  <-- INTI KEAMANAN
// Output 1: lolos  (msg.payload = objek perintah BERSIH, 6 field persis kontrak)
// Output 2: ditolak (msg.rejectReason diisi)
const ACTIONS  = ["turn_on", "turn_off"];
const TARGETS  = ["lampu", "kipas", "ac"];
const MODES    = ["immediate", "conditional"];
const TRIGGERS = ["room_empty_sec", "temp_c", "hum_pct"];
const COMPS    = [">", "<", ">=", "<=", "=="];

let raw = msg.payload;
if (typeof raw === "string") { try { raw = JSON.parse(raw); } catch (e) { raw = null; } }

msg.transcript = (raw && typeof raw.transcript === "string" && raw.transcript.trim())
    ? raw.transcript.trim()
    : String(msg.inputText || "").trim();

function summarize(r) {
    if (!r || typeof r !== "object") return String(r).slice(0, 80);
    const c = Object.assign({}, r); delete c.transcript;
    return JSON.stringify(c).slice(0, 160);
}
function reject(why) {
    msg.rejectReason = why;
    msg.rawSummary = summarize(raw);
    msg.payload = { status: "REJECTED", reason: why };
    return [null, msg];
}

if (!raw || typeof raw !== "object" || Array.isArray(raw)) return reject("Format perintah bukan objek JSON");
if (raw.__error) return reject(String(raw.__error));

const norm = v => (typeof v === "string" ? v.trim().toLowerCase() : v);
const action = norm(raw.action), target = norm(raw.target), mode = norm(raw.mode);

// Khusus audio ESP32 tanpa kata kunci "Woi Suki": abaikan diam-diam (bukan pelanggaran keamanan)
if (action === "ignored" && msg.source === "suara-esp32") {
    msg.ignored = true;
    msg.rejectReason = "Tanpa kata kunci 'Woi Suki'";
    msg.payload = { status: "IGNORED", reason: msg.rejectReason };
    return [null, msg];
}

if (!ACTIONS.includes(action)) return reject("action tidak diizinkan: " + action);
if (!TARGETS.includes(target)) return reject("target tidak diizinkan: " + target);
if (!MODES.includes(mode))     return reject("mode tidak diizinkan: " + mode);

let trigger_type = null, comparator = null, trigger_value = null;

if (mode === "conditional") {
    trigger_type = norm(raw.trigger_type);
    comparator   = typeof raw.comparator === "string" ? raw.comparator.trim() : raw.comparator;
    if (!TRIGGERS.includes(trigger_type)) return reject("trigger_type tidak diizinkan: " + trigger_type);
    if (!COMPS.includes(comparator))      return reject("comparator tidak diizinkan: " + comparator);

    if (raw.trigger_value === null || raw.trigger_value === "" || typeof raw.trigger_value === "boolean")
        return reject("trigger_value bukan angka");
    const v = Number(raw.trigger_value);
    if (!Number.isFinite(v)) return reject("trigger_value bukan angka");

    if (trigger_type === "temp_c"         && (v < 15 || v > 45))   return reject("suhu di luar rentang aman 15-45: " + v);
    if (trigger_type === "room_empty_sec" && (v < 10 || v > 3600)) return reject("durasi di luar rentang 10-3600 detik: " + v);
    if (trigger_type === "hum_pct"        && (v < 0  || v > 100))  return reject("kelembapan di luar rentang 0-100: " + v);
    trigger_value = trigger_type === "room_empty_sec" ? Math.round(v) : v;
}

// Validasi suhu AC opsional (khusus target="ac", rentang aman 16-30 C)
let ac_temp = undefined;
if (raw.ac_temp !== undefined && raw.ac_temp !== null && raw.ac_temp !== "") {
    if (target !== "ac") return reject("ac_temp hanya diizinkan untuk target ac");
    if (typeof raw.ac_temp === "boolean") return reject("ac_temp bukan angka");
    const tVal = Number(raw.ac_temp);
    if (!Number.isFinite(tVal)) return reject("ac_temp bukan angka");
    if (tVal < 16 || tVal > 30) return reject("suhu AC di luar rentang aman 16-30°C: " + tVal);
    ac_temp = Math.round(tVal);
}

// Objek bersih: 6 field kontrak (+ ac_temp hanya bila diisi untuk AC)
const clean = { action, target, mode, trigger_type, comparator, trigger_value };
if (ac_temp !== undefined) clean.ac_temp = ac_temp;
msg.payload = clean;
return [msg, null];
