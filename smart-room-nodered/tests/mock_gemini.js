#!/usr/bin/env node
/**
 * MOCK GEMINI - server palsu yang meniru endpoint generateContent.
 * Dipakai untuk mengembangkan/mengetes flow TANPA API key & tanpa internet.
 * Parser-nya sederhana (aturan kata kunci), BUKAN pengganti Gemini asli.
 *
 * Jalankan : node tests/mock_gemini.js            (port 8089)
 * Di Node-RED set env:  GEMINI_BASE_URL=http://localhost:8089   GEMINI_API_KEY=dummy
 * Audio    : mock tidak bisa mendengar; ia membalas dengan teks dari env MOCK_AUDIO_TEXT
 *            (default "hai asisten, nyalakan kipas").
 */
const http = require("http");
const PORT = process.env.MOCK_PORT || 8089;
const AUDIO_TEXT = process.env.MOCK_AUDIO_TEXT || "woi suki, nyalakan kipas";

function parse(text, isAudio) {
    const raw = String(text || "").trim();
    const wakeRx = /^\s*(woi|woy|wei|oi)\s+suki[,\s]*/i;
    if (isAudio && !wakeRx.test(raw)) {
        return { transcript: raw, action: "ignored", target: "none", mode: "immediate",
                 trigger_type: null, comparator: null, trigger_value: null };
    }
    const t = raw.toLowerCase()
        .replace(/^\s*(woi|woy|wei|oi)\s+suki[,\s]*/i, "")
        .replace(/^\s*(hai|halo|hey|hi)\s+\w+[,\s]+/, "")
        .trim();
    const out = { transcript: t, action: "unsupported", target: "unknown", mode: "immediate",
                  trigger_type: null, comparator: null, trigger_value: null };

    if (/\blampu\b/.test(t)) out.target = "lampu";
    else if (/\bkipas\b/.test(t)) out.target = "kipas";
    else if (/\bac\b|pendingin/.test(t)) out.target = "ac";
    else { const m = t.match(/(?:buka|tutup)\s+(.+)/); if (m) out.target = m[1].replace(/\s+sekarang$/, ""); }

    if (/set suhu|atur suhu|buka |tutup /.test(t)) return out;      // di luar kemampuan
    if (/matikan|padamkan|nonaktifkan|\bstop\b|\boff\b/.test(t)) out.action = "turn_off";
    else if (/nyalakan|hidupkan|aktifkan|\bon\b/.test(t)) out.action = "turn_on";
    if (out.action === "unsupported") return out;

    if (/\b(kalau|jika|apabila|ketika|bila)\b/.test(t)) {
        const n = t.match(/(\d+(?:[.,]\d+)?)/); const v = n ? parseFloat(n[1].replace(",", ".")) : null;
        if (/kosong|tidak ada (orang|gerakan)/.test(t)) {
            out.mode = "conditional"; out.trigger_type = "room_empty_sec"; out.comparator = ">=";
            out.trigger_value = /jam/.test(t) ? v * 3600 : /detik/.test(t) ? v : v * 60;
        } else if (/suhu|derajat|panas/.test(t)) {
            out.mode = "conditional"; out.trigger_type = "temp_c"; out.trigger_value = v;
            out.comparator = /di bawah|kurang/.test(t) ? "<" : ">";
        } else if (/lembap|lembab/.test(t)) {
            out.mode = "conditional"; out.trigger_type = "hum_pct"; out.trigger_value = v;
            out.comparator = /di bawah|kurang/.test(t) ? "<" : ">";
        }
    }
    return out;
}

http.createServer((req, res) => {
    let body = "";
    req.on("data", c => body += c);
    req.on("end", () => {
        let result, status = 200;
        try {
            if (req.method !== "POST" || !/:generateContent$/.test(req.url)) throw new Error("not found");
            const key = req.headers["x-goog-api-key"];
            if (!key) { status = 403; result = { error: { code: 403, message: "mock: API key missing" } }; }
            else {
                const j = JSON.parse(body);
                const parts = j.contents[0].parts;
                const audio = parts.find(p => p.inline_data);
                const txt = audio ? AUDIO_TEXT : (parts[0].text.match(/"""\n([\s\S]*?)\n"""/) || [, ""])[1];
                const obj = parse(txt, !!audio);
                console.log("[mock]", audio ? "(audio " + audio.inline_data.data.length + " b64)" : "(teks)", JSON.stringify(txt), "->", JSON.stringify(obj));
                result = { candidates: [{ content: { role: "model", parts: [{ text: JSON.stringify(obj) }] }, finishReason: "STOP" }] };
            }
        } catch (e) { status = 400; result = { error: { code: 400, message: String(e.message) } }; }
        res.writeHead(status, { "Content-Type": "application/json" });
        res.end(JSON.stringify(result));
    });
}).listen(PORT, () => console.log("Mock Gemini jalan di http://localhost:" + PORT));
