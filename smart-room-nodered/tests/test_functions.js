#!/usr/bin/env node
/** Unit test fungsi pendukung (telemetri, feedback, Blynk, history, rules). Jalankan: node tests/test_functions.js */
const fs = require("fs"), path = require("path");
const load = n => new Function("msg", "node", "flow", "env", fs.readFileSync(path.join(__dirname, "..", "functions", n + ".js"), "utf8"));
const store = {};
const flow = { get: k => store[k], set: (k, v) => { store[k] = v; } };
const node = { warn() {}, status() {} };
const env = o => ({ get: k => o[k] });
let fail = 0;
const t = (name, ok) => { if (!ok) fail++; console.log((ok ? "PASS " : "FAIL ") + name); };

// telemetry
let r = load("telemetry")({ payload: { temp: 28.5, hum: "61", pir: 1, lampu: 1, kipas: "off", ac: 0, rules: 2 } }, node, flow, env({}));
t("telemetry: 5 output terisi", r.every(x => x && x.payload !== undefined) && r[0].payload === 28.5 && r[1].payload === 61);
t("telemetry: aktuator teks benar", r[3].payload === "Lampu: ON  |  Kipas: OFF  |  AC: OFF");
let rFw = load("telemetry")({ payload: { pir_motion: false, temp_c: 27.5, hum_pct: 62.0, active_rules: 3, is_valid: true } }, node, flow, env({}));
t("telemetry: kompatibel skema firmware Orang 1 (temp_c/hum_pct/pir_motion/active_rules)",
  rFw[0].payload === 27.5 && rFw[1].payload === 62 && rFw[2].payload === "Tidak ada gerakan" && rFw[4].payload === "3");
t("telemetry: payload bukan objek diabaikan", load("telemetry")({ payload: "x" }, node, flow, env({})) === null);

// online check
store.lastTelemetryAt = Date.now() - 3000;
t("online: ONLINE", /^ONLINE/.test(load("online_check")({}, node, flow, env({})).payload));
store.lastTelemetryAt = Date.now() - 60000;
t("online: OFFLINE", /^OFFLINE/.test(load("online_check")({}, node, flow, env({})).payload));

// feedback
r = load("feedback")({ payload: { type: "rule_executed", target: "lampu", action: "turn_off", detail: "room_empty_sec >= 60" } }, node, flow, env({}));
t("feedback: rule_executed -> history + Blynk", r[0].entry.hasil === "RULE JALAN" && r[1] && /lampu/.test(r[1].blynkDesc));
rFw = load("feedback")({ payload: { status: "rule_triggered", detail: "rule_fired:lampu->turn_off", uptime_ms: 15000 } }, node, flow, env({}));
t("feedback: kompatibel firmware Orang 1 (status=rule_triggered -> RULE JALAN + Blynk)",
  rFw[0].entry.hasil === "RULE JALAN" && rFw[1] && rFw[1].blynkDesc === "rule_fired:lampu->turn_off");
rFw = load("feedback")({ payload: { status: "error", detail: "invalid_rule_json", uptime_ms: 15000 } }, node, flow, env({}));
t("feedback: kompatibel firmware Orang 1 (status=error -> ESP32 ERROR)", rFw[0].entry.hasil === "ESP32 ERROR" && rFw[1] === null);
r = load("feedback")({ payload: "teks biasa" }, node, flow, env({}));
t("feedback: teks biasa tidak crash & tanpa Blynk", r[0].entry.detail && r[1] === null);

// blynk poll / event tanpa token
t("blynk_poll: tanpa token -> null", load("blynk_poll")({}, node, flow, env({})) === null);
t("blynk_event: tanpa token -> null", load("blynk_event")({ blynkDesc: "x" }, node, flow, env({})) === null);
r = load("blynk_poll")({}, node, flow, env({ BLYNK_TOKEN: "abc" }));
t("blynk_poll: URL benar", r.url === "https://blynk.cloud/external/api/get?token=abc&v0&v1&v2&v3" && r.blynkKind === "poll");
r = load("blynk_event")({ blynkDesc: "lampu -> turn_off (a b)" }, node, flow, env({ BLYNK_TOKEN: "abc" }));
t("blynk_event: URL logEvent + encode", /logEvent\?token=abc&code=rule_triggered&description=lampu%20-%3E%20turn_off/.test(r.url));

// blynk handle
const H = load("blynk_handle"), e = env({ BLYNK_TOKEN: "abc" });
delete store.blynkLast;
r = H({ blynkKind: "poll", statusCode: 200, payload: { v0: "0", v1: "0", v2: "0", v3: "" } }, node, flow, e);
t("blynk_handle: polling pertama hanya baseline (tidak eksekusi)", r[0] === null && r[1] === null);
r = H({ blynkKind: "poll", statusCode: 200, payload: { v0: "1", v1: "0", v2: "0", v3: "" } }, node, flow, e);
t("blynk_handle: V0 berubah -> lampu turn_on", r[0].length === 1 && r[0][0].payload.target === "lampu" && r[0][0].payload.action === "turn_on");
r = H({ blynkKind: "poll", statusCode: 200, payload: { v0: "1", v1: "0", v2: "0", v3: "matikan kipas" } }, node, flow, e);
t("blynk_handle: V3 teks -> ke Gemini + reset V3", r[1].inputText === "matikan kipas" && /update\?token=abc&v3=$/.test(r[2].url));
t("blynk_handle: abaikan balasan non-poll", H({ blynkKind: "event", statusCode: 200, payload: {} }, node, flow, e) === null);
t("blynk_handle: error HTTP tidak crash", H({ blynkKind: "poll", statusCode: 400, payload: { error: "x" } }, node, flow, e) === null);

// history & rules mirror & manual
r = load("history")({ entry: { sumber: "x", transkrip: "halo", hasil: "DITOLAK", detail: "d" } }, node, flow, env({}));
t("history: 5 output, notif merah", r.length === 5 && r[4].color === "#c62828" && Array.isArray(r[0].payload));
const cmd = { action: "turn_off", target: "lampu", mode: "conditional", trigger_type: "room_empty_sec", comparator: ">=", trigger_value: 60 };
load("rules_mirror")({ topic: "room/rules/new", cmd }, node, flow, env({}));
r = load("rules_mirror")({ topic: "room/rules/new", cmd }, node, flow, env({}));
t("rules_mirror: duplikat tidak ditambah", r.payload.length === 1);
t("rules_mirror: immediate diabaikan", load("rules_mirror")({ topic: "room/command/now", cmd }, node, flow, env({})) === null);
r = load("clear_rules")({}, node, flow, env({}));
t("clear_rules: topic benar & mirror kosong", r[0].topic === "room/rules/clear" && r[1].payload.length === 0 && store.rules.length === 0);
r = load("manual_command")({ payload: "ac|turn_off" }, node, flow, env({}));
t("manual_command: payload benar", r.payload.target === "ac" && r.payload.mode === "immediate");
r = load("manual_command")({ payload: "ac|turn_on|22" }, node, flow, env({}));
t("manual_command: ac dengan suhu 22C", r.payload.target === "ac" && r.payload.ac_temp === 22);
t("manual_command: format salah -> null", load("manual_command")({ payload: "xxx" }, node, flow, env({})) === null);

// ui_sync (modern dashboard state aggregator)
delete store.uiState;
delete store.lastTelemetryAt;
r = load("ui_sync")({}, node, flow, env({}));
t("ui_sync: standby awal sebelum ada ESP32", r.payload.espStatus === "STANDBY" && r.payload.devices.kipas.on === false);
r = load("ui_sync")({ cmd: { mode: "immediate", target: "kipas", action: "turn_on" } }, node, flow, env({}));
t("ui_sync: update optimistik aktuator saat command dipublish", r.payload.devices.kipas.on === true && r.payload.devices.kipas.source === "command");
r = load("ui_sync")({ topic: "room/status/telemetry", payload: { temp_c: 26.4, hum_pct: 58, pir_motion: true, active_rules: 2 } }, node, flow, env({}));
t("ui_sync: telemetri ESP32 -> ONLINE + sensor terisi + tempSeries tercatat",
  r.payload.espStatus === "ONLINE" && r.payload.temp === 26.4 && r.payload.pir === true && r.payload.rulesCount === 2 && r.payload.tempSeries.length === 1);

// ui_router (3-column app action router)
const R = load("ui_router");
r = R({ payload: { uiAction: "command", text: "nyalakan lampu" } }, node, flow, env({}));
t("ui_router: command -> output 0", r[0].payload === "nyalakan lampu" && r[1] === null && r[2] === null);
r = R({ payload: { uiAction: "manual", command: "kipas|turn_on" } }, node, flow, env({}));
t("ui_router: manual -> output 1", r[0] === null && r[1].payload === "kipas|turn_on" && r[2] === null);
r = R({ payload: { uiAction: "clear_rules" } }, node, flow, env({}));
t("ui_router: clear_rules -> output 2", r[0] === null && r[1] === null && r[2].payload === "clear");

// wake word "Woi Suki": audio tanpa kata kunci -> IGNORED diam-diam (tanpa MQTT alert/buzzer)
const V = load("validator"), PR = load("prepare_reject"), REP = load("reply");
const ignIn = { source: "suara-esp32", res: {}, payload: { transcript: "eh besok kuliah jam berapa", action: "ignored", target: "none", mode: "immediate", trigger_type: null, comparator: null, trigger_value: null } };
const vRes = V(ignIn, node, flow, env({}));
t("wake-word: validator menandai audio tanpa 'Woi Suki' sebagai ignored", vRes[0] === null && vRes[1].ignored === true);
const prRes = PR(vRes[1], node, flow, env({}));
t("wake-word: prepare_reject tidak kirim MQTT buzzer & tidak catat security error", prRes[0] === null && !prRes[1].entry);
const repRes = REP(prRes[1], node, flow, env({}));
t("wake-word: reply membalas HTTP 200 IGNORED", repRes.statusCode === 200 && repRes.payload.status === "IGNORED");

// parse_gemini
const P = load("parse_gemini");
const ok = { statusCode: 200, payload: { candidates: [{ content: { parts: [{ text: '```json\n{"action":"turn_on","target":"lampu"}\n```' }] } }] }, geminiBody: "{}", reqHeaders: {} };
r = P(ok, node, flow, env({}));
t("parse_gemini: code fence dibersihkan", r[0] && r[0].payload.action === "turn_on" && !r[0].reqHeaders);
r = P({ statusCode: 200, payload: { candidates: [{ content: { parts: [{ text: "bukan json" }] } }] }, geminiBody: "{}", reqHeaders: {} }, node, flow, env({}));
t("parse_gemini: JSON rusak -> retry", r[0] === null && r[1].retryCount === 1);
r = P({ statusCode: 200, retryCount: 1, payload: { candidates: [{ content: { parts: [{ text: "bukan json" }] } }] } }, node, flow, env({}));
t("parse_gemini: retry habis -> __error", r[0].payload.__error);
r = P({ statusCode: 403, payload: { error: { message: "API key invalid" } } }, node, flow, env({}));
t("parse_gemini: 403 tidak di-retry", r[0].payload.__error.includes("403"));
r = P({ statusCode: 200, payload: { candidates: [{ content: { parts: [{ thought: true, text: "mikir" }, { text: '[{"action":"turn_off","target":"ac"}]' }] } }] } }, node, flow, env({}));
t("parse_gemini: bagian 'thought' diabaikan & array diambil elemen pertama", r[0].payload.target === "ac");

console.log(fail ? "\n" + fail + " TES GAGAL" : "\nSemua tes lolos"); process.exit(fail ? 1 : 0);
