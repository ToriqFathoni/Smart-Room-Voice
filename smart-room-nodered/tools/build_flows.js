#!/usr/bin/env node
/**
 * Membangun flows.json dari functions/*.js + templates/* + gemini_system_prompt.txt
 * Jalankan:  node tools/build_flows.js
 * Edit logika di folder functions/ dan UI di templates/ (bukan langsung di flows.json), lalu build ulang.
 */
const fs = require("fs");
const path = require("path");
const root = path.join(__dirname, "..");
const readFn  = n => fs.readFileSync(path.join(root, "functions", n + ".js"), "utf8").trim() + "\n";
const readTpl = n => fs.readFileSync(path.join(root, "templates", n), "utf8").trim() + "\n";
const prompt  = fs.readFileSync(path.join(root, "gemini_system_prompt.txt"), "utf8").trim();
const sttScriptPath = path.join(root, "tools", "stt_gate.py");

const T = "tab_main";
const nodes = [];
const add = n => { nodes.push(n); return n; };

// ---------- KONFIGURASI ----------
add({ id: T, type: "tab", label: "Smart Room", disabled: false, info: "Smart Room Voice & NLP Control - Orang 4 (Cloud AI Orchestrator)" });

add({ id: "cfg_broker", type: "mqtt-broker", name: "Mosquitto Lokal", broker: "localhost", port: "1883",
      clientid: "nodered-smartroom", autoConnect: true, usetls: false, protocolVersion: "4", keepalive: "60",
      cleansession: true, autoUnsubscribe: true, birthTopic: "", birthQos: "0", birthRetain: "false", birthPayload: "", birthMsg: {},
      closeTopic: "", closeQos: "0", closeRetain: "false", closePayload: "", closeMsg: {},
      willTopic: "", willQos: "0", willRetain: "false", willPayload: "", willMsg: {}, userProps: "", sessionExpiry: "" });

add({ id: "ui_base", type: "ui-base", name: "SmartRoom.", path: "/dashboard", appIcon: "", includeClientData: true,
      acceptsClientConfig: ["ui-notification", "ui-control"], showPathInSidebar: false, headerContent: "none",
      navigationStyle: "none", titleBarStyle: "hidden", showReconnectNotification: true,
      notificationDisplayTime: 1, showDisconnectNotification: true, allowInstall: false });

add({ id: "ui_theme", type: "ui-theme", name: "SmartRoom Seamless Light",
      colors: { surface: "#ffffff", primary: "#0d9488", bgPage: "#ffffff", groupBg: "#ffffff", groupOutline: "#ffffff" },
      sizes: { density: "default", pagePadding: "0px", groupGap: "0px", groupBorderRadius: "0px", widgetGap: "0px" } });

add({ id: "ui_page", type: "ui-page", name: "SmartRoom.", ui: "ui_base", path: "/", icon: "mdi-home-outline", layout: "grid", theme: "ui_theme",
      breakpoints: [{ name: "Default", px: "0", cols: "12" }, { name: "Tablet", px: "576", cols: "12" },
                    { name: "Small Desktop", px: "768", cols: "12" }, { name: "Desktop", px: "1024", cols: "12" }],
      order: 1, className: "", visible: "true", disabled: "false" });

add({ id: "g_shell", type: "ui-group", name: "SmartRoom Seamless Shell", page: "ui_page", width: "12", height: "1", order: 1,
      showTitle: false, className: "sr-shell-group", visible: "true", disabled: "false", groupType: "default" });

// ---------- HELPER NODE ----------
const comment = (id, name, x, y, info) => add({ id, type: "comment", z: T, name, info: info || "", x, y, wires: [] });
const fn = (id, name, file, outputs, x, y, wires, extra) => {
    const code = readFn(file)
        .replace("__SYSTEM_PROMPT_JSON__", () => JSON.stringify(prompt))
        .replace("__STT_SCRIPT_JSON__", () => JSON.stringify(sttScriptPath));
    return add(Object.assign({ id, type: "function", z: T, name, func: code, outputs, timeout: 0, noerr: 0,
                               initialize: "", finalize: "", libs: [], x, y, wires }, extra || {}));
};
const w = (...outs) => outs;

// Global Seamless CSS Page Style
add({ id: "tpl_page_style", type: "ui-template", z: T, group: "", page: "ui_page", ui: "", name: "Seamless App CSS",
      order: 0, width: "0", height: "0", head: "", format: readTpl("page_style.css"),
      storeOutMessages: false, passthru: false, resendOnRefresh: true, templateScope: "page:style", className: "",
      x: 150, y: 40, wires: [[]] });

// ==========================================================
// BAGIAN A: INPUT -> GEMINI -> VALIDATOR -> MQTT
// ==========================================================
comment("c_a", "A. INPUT (Dashboard 3-Kolom Seamless, HTTP /api/text & /api/voice, Blynk) -> Gemini -> Validator -> MQTT", 460, 40);

// A1 Unified Seamless 3-Column App Shell
add({ id: "tpl_app", type: "ui-template", z: T, group: "g_shell", page: "", ui: "", name: "UI: SmartRoom 3-Column App",
      order: 1, width: "0", height: "0", head: "", format: readTpl("smart_room_app.vue"),
      storeOutMessages: true, passthru: false, resendOnRefresh: true, templateScope: "local", className: "",
      x: 170, y: 110, wires: [["f_ui_router"]] });

fn("f_ui_router", "UI Action Router", "ui_router", 3, 410, 110, w(["f_norm_dash"], ["f_manual"], ["f_clear"]));
fn("f_norm_dash", "Normalize Teks (Dashboard)", "norm_dashboard", 1, 640, 90, w(["f_build"]));
fn("f_manual", "Manual Command", "manual_command", 1, 640, 290, w(["f_validate"]));
fn("f_clear", "Clear Rules", "clear_rules", 3, 640, 360, w(["mqtt_out_main", "f_ui_sync"], ["f_ui_sync"], ["f_history"]));

// A2 HTTP teks
add({ id: "http_text", type: "http in", z: T, name: "POST /api/text", url: "/api/text", method: "post", upload: false, swaggerDoc: "",
      x: 150, y: 180, wires: [["f_norm_text"]] });
fn("f_norm_text", "Normalize Teks (HTTP)", "norm_http_text", 2, 410, 180, w(["f_build"], ["http_res"]));

// A3 HTTP suara -> Gerbang STT Gratis + Filter Ketat "Woi Suki" (sebelum Gemini!)
add({ id: "http_voice", type: "http in", z: T, name: "POST /api/voice (audio WAV)", url: "/api/voice", method: "post", upload: false, swaggerDoc: "",
      x: 170, y: 240, wires: [["f_norm_voice"]] });
fn("f_norm_voice", "Normalize Audio (HTTP)", "norm_http_voice", 2, 410, 240, w(["f_voice_gate"], ["http_res"]));
fn("f_voice_gate", "Voice Wake Gate (Woi Suki)", "voice_wake_gate", 2, 640, 240, w(["f_build"], ["http_res"]), {
    libs: [
        { var: "fs", module: "fs" },
        { var: "os", module: "os" },
        { var: "path", module: "path" },
        { var: "cp", module: "child_process" }
    ]
});

// A5 Gemini
fn("f_build", "Build Gemini Request", "build_request", 2, 880, 150, w(["http_gemini"], ["f_validate"]));
add({ id: "http_gemini", type: "http request", z: T, name: "Gemini API", method: "POST", ret: "obj", paytoqs: "ignore", url: "",
      tls: "", persist: false, proxy: "", insecureHTTPParser: false, authType: "", senderr: false, headers: [],
      x: 1100, y: 150, wires: [["f_parse"]] });
fn("f_parse", "Parse Gemini Response", "parse_gemini", 2, 1320, 150, w(["f_validate"], ["http_gemini"]));
add({ id: "catch_gemini", type: "catch", z: T, name: "Error jaringan Gemini", scope: ["http_gemini"], uncaught: false, x: 1100, y: 210, wires: [["f_catch_gemini"]] });
fn("f_catch_gemini", "Gemini Network Error", "catch_gemini", 1, 1320, 210, w(["f_validate"]));

// A6 Validator -> publish / reject
fn("f_validate", "Validator Skema & Whitelist", "validator", 2, 1100, 310, w(["f_publish"], ["f_reject"]));
fn("f_publish", "Prepare Publish", "prepare_publish", 2, 1350, 290, w(["mqtt_out_main"], ["f_rules_mirror", "f_history", "f_ui_sync", "f_reply"]));
fn("f_reject", "Prepare Reject", "prepare_reject", 2, 1350, 350, w(["mqtt_out_main"], ["f_history", "f_reply"]));
add({ id: "mqtt_out_main", type: "mqtt out", z: T, name: "MQTT Out (room/*)", topic: "", qos: "1", retain: "false", respTopic: "", contentType: "",
      userProps: "", correl: "", expiry: "", broker: "cfg_broker", x: 1640, y: 320, wires: [] });
fn("f_rules_mirror", "Rules Mirror", "rules_mirror", 1, 1640, 390, w(["f_ui_sync"]));
fn("f_reply", "HTTP Reply", "reply", 1, 1640, 450, w(["http_res"]));
add({ id: "http_res", type: "http response", z: T, name: "HTTP Response", statusCode: "", headers: {}, x: 1850, y: 450, wires: [] });

// A7 History (notifikasi toast modern ditangani langsung di dalam smart_room_app.vue)
fn("f_history", "Log History", "history", 5, 1640, 530,
   w(["f_ui_sync"], [], [], [], []));

// ==========================================================
// BAGIAN B: TELEMETRI, STATUS ESP32 & UI STATE SYNC
// ==========================================================
comment("c_b", "B. TELEMETRI & FEEDBACK dari ESP32-S3 (room/status/*) -> UI State Sync -> SmartRoom 3-Column App", 360, 620);
add({ id: "mqtt_in_tele", type: "mqtt in", z: T, name: "room/status/telemetry", topic: "room/status/telemetry", qos: "1",
      datatype: "auto-detect", broker: "cfg_broker", nl: false, rap: true, rh: 0, inputs: 0, x: 170, y: 680, wires: [["f_tele", "f_ui_sync"]] });
fn("f_tele", "Telemetry Split", "telemetry", 5, 410, 680, w([], [], [], [], []));

add({ id: "inj_online", type: "inject", z: T, name: "sync tiap 5 dtk", props: [{ p: "payload" }], repeat: "5", crontab: "", once: true, onceDelay: "0.5",
      topic: "", payload: "", payloadType: "date", x: 170, y: 750, wires: [["f_online", "f_ui_sync"]] });
fn("f_online", "ESP32 Online Check", "online_check", 1, 410, 750, w([]));

fn("f_ui_sync", "UI State Sync", "ui_sync", 1, 1350, 680, w(["tpl_app"]));

add({ id: "mqtt_in_fb", type: "mqtt in", z: T, name: "room/status/feedback", topic: "room/status/feedback", qos: "1",
      datatype: "auto-detect", broker: "cfg_broker", nl: false, rap: true, rh: 0, inputs: 0, x: 170, y: 830, wires: [["f_fb"]] });
fn("f_fb", "ESP32 Feedback", "feedback", 2, 410, 830, w(["f_history"], ["f_blynk_event"]));

// ==========================================================
// BAGIAN C: BLYNK (notifikasi push + kontrol cadangan)
// ==========================================================
comment("c_c", "C. BLYNK: push notifikasi (logEvent) + kontrol cadangan (polling V0-V3). Aktif jika env BLYNK_TOKEN di-set", 400, 920);
fn("f_blynk_event", "Blynk Push Event", "blynk_event", 1, 660, 830, w(["http_blynk"]));
add({ id: "inj_blynk", type: "inject", z: T, name: "poll tiap 3 dtk", props: [{ p: "payload" }], repeat: "3", crontab: "", once: true, onceDelay: "5",
      topic: "", payload: "", payloadType: "date", x: 170, y: 980, wires: [["f_blynk_poll"]] });
fn("f_blynk_poll", "Blynk Poll", "blynk_poll", 1, 410, 980, w(["http_blynk"]));
add({ id: "http_blynk", type: "http request", z: T, name: "Blynk Cloud API", method: "use", ret: "obj", paytoqs: "ignore", url: "",
      tls: "", persist: false, proxy: "", insecureHTTPParser: false, authType: "", senderr: false, headers: [], x: 890, y: 980, wires: [["f_blynk_handle"]] });
fn("f_blynk_handle", "Blynk Handle", "blynk_handle", 3, 1130, 980, w(["f_validate"], ["f_build"], ["http_blynk"]));
add({ id: "catch_blynk", type: "catch", z: T, name: "Error jaringan Blynk (diam)", scope: ["http_blynk"], uncaught: false, x: 890, y: 1040, wires: [[]] });

// ---------- TULIS ----------
const out = path.join(root, "flows.json");
fs.writeFileSync(out, JSON.stringify(nodes, null, 2) + "\n");
console.log("OK: " + nodes.length + " node ditulis ke " + out);
