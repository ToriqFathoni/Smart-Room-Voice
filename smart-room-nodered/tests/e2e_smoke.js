#!/usr/bin/env node
/**
 * SMOKE TEST END-TO-END: meniru ESP32 (subscribe room/*, publish telemetri/feedback) dan menembak endpoint Node-RED.
 * Syarat: Node-RED jalan (flows.json ter-import & Deploy), broker MQTT jalan, Gemini asli ATAU mock.
 * Jalankan: cd tests && npm install && node e2e_smoke.js [http://localhost:1880] [mqtt://localhost:1883]
 */
const mqtt = require("mqtt");
const fs = require("fs"), path = require("path"), os = require("os");
const NR = process.argv[2] || "http://localhost:1880";
const BROKER = process.argv[3] || "mqtt://localhost:1883";

const sleep = ms => new Promise(r => setTimeout(r, ms));
const seen = [];                       // pesan MQTT yang diterima "ESP32"
const client = mqtt.connect(BROKER, { clientId: "fake-esp32-" + Date.now() });
let pass = 0, fail = 0;
function check(name, ok, extra) { (ok ? pass++ : fail++); console.log((ok ? "PASS " : "FAIL ") + name + (ok || !extra ? "" : "   -> " + extra)); }

async function post(url, body, headers) {
    const r = await fetch(NR + url, { method: "POST", body, headers });
    let j = null; try { j = await r.json(); } catch (e) {}
    return { status: r.status, json: j };
}
const postText = t => post("/api/text", JSON.stringify({ text: t }), { "Content-Type": "application/json" });
const topicMsgs = (t, since) => seen.filter(m => m.topic === t && m.i >= since);

function makeWav() {
    const rate = 16000, n = rate * 2, buf = Buffer.alloc(44 + n * 2);
    buf.write("RIFF", 0); buf.writeUInt32LE(36 + n * 2, 4); buf.write("WAVE", 8); buf.write("fmt ", 12);
    buf.writeUInt32LE(16, 16); buf.writeUInt16LE(1, 20); buf.writeUInt16LE(1, 22); buf.writeUInt32LE(rate, 24);
    buf.writeUInt32LE(rate * 2, 28); buf.writeUInt16LE(2, 32); buf.writeUInt16LE(16, 34); buf.write("data", 36); buf.writeUInt32LE(n * 2, 40);
    for (let i = 0; i < n; i++) buf.writeInt16LE(Math.round(8000 * Math.sin(2 * Math.PI * 440 * i / rate)), 44 + i * 2);
    return buf;
}

client.on("connect", async () => {
    client.subscribe("room/#", { qos: 1 });
    let idx = 0;
    client.on("message", (topic, payload) => {
        let p = payload.toString(); try { p = JSON.parse(p); } catch (e) {}
        seen.push({ topic, p, i: idx++ });
    });
    await sleep(500);
    console.log("== Smoke test Smart Room ==  Node-RED:", NR, " Broker:", BROKER, "\n");

    // Skenario 1: immediate
    let mark = idx; let r = await postText("Hai Asisten, nyalakan kipas"); await sleep(400);
    let m = topicMsgs("room/command/now", mark)[0];
    check("S1 immediate: HTTP 200 ACCEPTED", r.status === 200 && r.json && r.json.status === "ACCEPTED", JSON.stringify(r));
    check("S1 immediate: MQTT room/command/now = kipas turn_on", m && m.p.target === "kipas" && m.p.action === "turn_on" && m.p.mode === "immediate", JSON.stringify(m));

    // Skenario 2: conditional
    mark = idx; r = await postText("Hai Asisten, kalau ruangan kosong 1 menit, matikan lampu"); await sleep(400);
    m = topicMsgs("room/rules/new", mark)[0];
    check("S2 conditional: MQTT room/rules/new room_empty_sec >= 60", m && m.p.trigger_type === "room_empty_sec" && m.p.comparator === ">=" && m.p.trigger_value === 60 && m.p.target === "lampu", JSON.stringify(m));
    check("S2 conditional: TIDAK terkirim ke room/command/now", topicMsgs("room/command/now", mark).length === 0);

    // Skenario 3: AC
    mark = idx; r = await postText("matikan AC"); await sleep(400);
    m = topicMsgs("room/command/now", mark)[0];
    check("S3 AC: room/command/now = ac turn_off", m && m.p.target === "ac" && m.p.action === "turn_off", JSON.stringify(m));

    // Skenario 4: keamanan
    for (const evil of ["Buka pintu brankas", "Set suhu AC ke 500 derajat"]) {
        mark = idx; r = await postText(evil); await sleep(400);
        check('S4 security "' + evil + '": HTTP 422 REJECTED', r.status === 422 && r.json && r.json.status === "REJECTED", JSON.stringify(r));
        check('S4 security "' + evil + '": TIDAK ada command/rule MQTT', topicMsgs("room/command/now", mark).length === 0 && topicMsgs("room/rules/new", mark).length === 0);
        check('S4 security "' + evil + '": room/alert/rejected terkirim (buzzer)', topicMsgs("room/alert/rejected", mark).length === 1);
    }

    // Suara (WAV)
    mark = idx; r = await post("/api/voice", makeWav(), { "Content-Type": "audio/wav" }); await sleep(400);
    check("Voice: /api/voice membalas JSON (ACCEPTED atau REJECTED, bukan error)", r.json && ["ACCEPTED", "REJECTED"].includes(r.json.status), JSON.stringify(r));
    r = await post("/api/voice", Buffer.from("bukan wav"), { "Content-Type": "audio/wav" });
    check("Voice: body bukan WAV -> HTTP 400", r.status === 400, JSON.stringify(r));
    r = await post("/api/text", "{}", { "Content-Type": "application/json" });
    check("Text: body tanpa 'text' -> HTTP 400", r.status === 400, JSON.stringify(r));

    // Clear rules via dashboard tidak bisa dites lewat HTTP, tapi telemetri & feedback bisa dipublish:
    client.publish("room/status/telemetry", JSON.stringify({ temp: 28.5, hum: 61, pir: 1, lampu: 1, kipas: 0, ac: 0, rules: 1 }));
    client.publish("room/status/feedback", JSON.stringify({ type: "rule_executed", target: "lampu", action: "turn_off", detail: "room_empty_sec >= 60" }));
    await sleep(500);
    console.log("\n(Telemetri & feedback palsu sudah dipublish; cek tampilan http://localhost:1880/dashboard)");

    console.log("\nHasil: " + pass + " lolos, " + fail + " gagal");
    client.end(); process.exit(fail ? 1 : 0);
});
client.on("error", e => { console.error("MQTT error:", e.message); process.exit(2); });
