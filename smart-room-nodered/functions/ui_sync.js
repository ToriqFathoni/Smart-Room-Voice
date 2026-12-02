// FUNCTION NODE: UI State Sync   (Outputs: 1)
// Menggabungkan state telemetri ESP32, tren suhu/kelembapan, status perangkat, aturan aktif, & riwayat aktivitas untuk UI 3-kolom terpadu.
const on  = v => v === 1 || v === true || v === "1" || String(v).toLowerCase() === "on";
const num = v => (v !== null && v !== undefined && v !== "" && Number.isFinite(+v)) ? +v : null;
const waktu = new Date().toLocaleTimeString("en-GB", { hour12: false, timeZone: "Asia/Jakarta" });
const hhmm  = waktu.slice(0, 5);

const state = flow.get("uiState") || {
    espStatus: "STANDBY",
    espLabel: "Siap Uji · Menunggu ESP32",
    lastSeenSec: null,
    temp: null,
    hum: null,
    pir: null,
    telemetryRules: null,
    rulesCount: 0,
    tempSeries: [],
    humSeries: [],
    devices: {
        lampu: { on: false, source: "init", updatedAt: "-" },
        kipas: { on: false, source: "init", updatedAt: "-" },
        ac:    { on: false, temp: 24, source: "init", updatedAt: "-" }
    },
    stats: { total: 0, accepted: 0, rejected: 0, rulesFired: 0 },
    lastEvent: null,
    history: [],
    rules: []
};

// 1. Update dari telemetri MQTT ESP32
if (msg.topic === "room/status/telemetry" && msg.payload && typeof msg.payload === "object") {
    const t = msg.payload;
    flow.set("lastTelemetryAt", Date.now());
    const tempVal  = t.temp !== undefined ? t.temp : t.temp_c;
    const humVal   = t.hum !== undefined ? t.hum : t.hum_pct;
    const pirVal   = t.pir !== undefined ? t.pir : t.pir_motion;
    const rulesVal = t.rules !== undefined ? t.rules : t.active_rules;
    const lampuVal = t.lampu !== undefined ? t.lampu : t.lamp;
    const kipasVal = t.kipas !== undefined ? t.kipas : t.fan;

    if (num(tempVal) !== null) {
        const tv = Math.round(num(tempVal) * 10) / 10;
        state.temp = tv;
        state.tempSeries = (state.tempSeries || []).concat([{ t: hhmm, v: tv }]).slice(-8);
    }
    if (num(humVal) !== null) {
        const hv = Math.round(num(humVal) * 10) / 10;
        state.hum = hv;
        state.humSeries = (state.humSeries || []).concat([{ t: hhmm, v: hv }]).slice(-8);
    }
    if (pirVal !== undefined)   state.pir = on(pirVal);
    if (num(rulesVal) !== null) state.telemetryRules = Math.round(num(rulesVal));

    if (lampuVal !== undefined) state.devices.lampu = { on: on(lampuVal), source: "telemetry", updatedAt: waktu };
    if (kipasVal !== undefined) state.devices.kipas = { on: on(kipasVal), source: "telemetry", updatedAt: waktu };
    if (t.ac !== undefined || t.ac_temp !== undefined) {
        const prevTemp = (state.devices.ac && state.devices.ac.temp) ? state.devices.ac.temp : 24;
        const nextTemp = num(t.ac_temp) !== null ? Math.round(num(t.ac_temp)) : prevTemp;
        state.devices.ac = {
            on: t.ac !== undefined ? on(t.ac) : !!(state.devices.ac && state.devices.ac.on),
            temp: nextTemp,
            source: "telemetry",
            updatedAt: waktu
        };
    }
}

// 2. Update optimistik aktuator saat perintah immediate dipublish
if (msg.cmd && msg.cmd.mode === "immediate" && state.devices[msg.cmd.target]) {
    const prev = state.devices[msg.cmd.target];
    const next = {
        on: msg.cmd.action === "turn_on",
        source: "command",
        updatedAt: waktu
    };
    if (msg.cmd.target === "ac") {
        next.temp = msg.cmd.ac_temp !== undefined ? msg.cmd.ac_temp : (prev.temp || 24);
    }
    state.devices[msg.cmd.target] = next;
}

// 3. Sinkronkan status koneksi ESP32
const lastTele = flow.get("lastTelemetryAt");
if (!lastTele) {
    state.espStatus = "STANDBY";
    state.espLabel  = "Siap Uji · Menunggu ESP32";
    state.lastSeenSec = null;
} else {
    const sec = Math.max(0, Math.round((Date.now() - lastTele) / 1000));
    state.lastSeenSec = sec;
    if (sec < 30) {
        state.espStatus = "ONLINE";
        state.espLabel  = "Online · " + sec + " dtk lalu";
    } else {
        state.espStatus = "OFFLINE";
        state.espLabel  = "Offline · " + sec + " dtk lalu";
    }
}

// 4. Sinkronkan rules, history, & statistik sesi
const mirrorRules = flow.get("rules") || [];
if (msg.topic === "room/rules/clear") state.telemetryRules = 0;
state.rules = mirrorRules;
state.rulesCount = state.espStatus === "ONLINE" && state.telemetryRules !== null
    ? state.telemetryRules
    : mirrorRules.length;

const hist = flow.get("history") || [];
state.history = hist;
state.lastEvent = hist.length > 0 ? hist[0] : null;
state.stats = flow.get("sessionStats") || { total: 0, accepted: 0, rejected: 0, rulesFired: 0 };

flow.set("uiState", state);
return { payload: state };
