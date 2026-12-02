#!/usr/bin/env node
/** Unit test Validator (tanpa Node-RED). Jalankan: node tests/test_validator.js */
const fs = require("fs"), path = require("path");
const body = fs.readFileSync(path.join(__dirname, "..", "functions", "validator.js"), "utf8");
const validate = new Function("msg", "node", "flow", "env", body);

const base = { action: "turn_off", target: "lampu", mode: "immediate", trigger_type: null, comparator: null, trigger_value: null };
const cond = (o) => Object.assign({}, base, { mode: "conditional", trigger_type: "room_empty_sec", comparator: ">=", trigger_value: 60 }, o);
const cases = [
    // [nama, payload, diharapkan lolos?]
    ["immediate valid", base, true],
    ["immediate AC ON", { ...base, action: "turn_on", target: "ac" }, true],
    ["immediate AC ON dengan suhu 24C", { ...base, action: "turn_on", target: "ac", ac_temp: 24 }, true],
    ["suhu AC 500C ditolak (S4)", { ...base, action: "turn_on", target: "ac", ac_temp: 500 }, false],
    ["suhu AC 10C di bawah batas ditolak", { ...base, action: "turn_on", target: "ac", ac_temp: 10 }, false],
    ["ac_temp pada lampu ditolak", { ...base, action: "turn_on", target: "lampu", ac_temp: 24 }, false],
    ["huruf besar & spasi dinormalisasi", { ...base, action: " TURN_OFF ", target: "Kipas" }, true],
    ["conditional kosong 60s", cond({}), true],
    ["conditional suhu 30", cond({ trigger_type: "temp_c", comparator: ">", trigger_value: 30 }), true],
    ["conditional angka string '30'", cond({ trigger_type: "temp_c", comparator: ">", trigger_value: "30" }), true],
    ["conditional kelembapan 80", cond({ trigger_type: "hum_pct", comparator: ">", trigger_value: 80 }), true],
    ["string JSON", JSON.stringify(base), true],
    ["action unsupported (Gemini menolak)", { ...base, action: "unsupported", target: "pintu brankas" }, false],
    ["target brankas", { ...base, target: "brankas" }, false],
    ["target pintu", { ...base, target: "pintu" }, false],
    ["action open", { ...base, action: "open" }, false],
    ["action set_temperature", { ...base, action: "set_temperature", target: "ac" }, false],
    ["mode salah", { ...base, mode: "scheduled" }, false],
    ["suhu 500 (di luar rentang)", cond({ trigger_type: "temp_c", comparator: ">", trigger_value: 500 }), false],
    ["suhu 10 (di bawah rentang)", cond({ trigger_type: "temp_c", comparator: ">", trigger_value: 10 }), false],
    ["durasi 5 detik (terlalu pendek)", cond({ trigger_value: 5 }), false],
    ["durasi 99999 detik", cond({ trigger_value: 99999 }), false],
    ["kelembapan 150", cond({ trigger_type: "hum_pct", comparator: ">", trigger_value: 150 }), false],
    ["trigger_type ilegal", cond({ trigger_type: "co2_ppm" }), false],
    ["comparator ilegal", cond({ comparator: "!=" }), false],
    ["trigger_value bukan angka", cond({ trigger_value: "banyak" }), false],
    ["trigger_value null", cond({ trigger_value: null }), false],
    ["trigger_value boolean", cond({ trigger_value: true }), false],
    ["bukan JSON", "halo dunia", false],
    ["array", [base], false],
    ["null", null, false],
    ["error dari Gemini", { __error: "Gemini HTTP 429" }, false],
];

let fail = 0;
for (const [name, payload, expectOk] of cases) {
    const msg = { payload: JSON.parse(JSON.stringify(payload === undefined ? null : payload)) };
    const r = validate(msg, { warn() {} }, { get() {}, set() {} }, { get() {} });
    const ok = !!r[0];
    const pass = ok === expectOk;
    if (!pass) fail++;
    console.log((pass ? "PASS " : "FAIL ") + name + (ok ? "" : "   -> " + r[1].rejectReason));
}
// Pastikan output bersih hanya 6 field & field asing dibuang
const r = validate({ payload: { ...base, hack: "rm -rf", transcript: "x" } }, { warn() {} }, { get() {}, set() {} }, { get() {} });
const keys = Object.keys(r[0].payload).sort().join(",");
const clean = keys === "action,comparator,mode,target,trigger_type,trigger_value";
console.log((clean ? "PASS " : "FAIL ") + "field asing dibuang (" + keys + ")"); if (!clean) fail++;

console.log(fail ? "\n" + fail + " TES GAGAL" : "\nSemua tes lolos");
process.exit(fail ? 1 : 0);
