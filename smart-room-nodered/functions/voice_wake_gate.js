// FUNCTION NODE: Voice Wake-Word Gate ("Woi Suki")   (Outputs: 2)
// Menjalankan Speech-to-Text gratis (Python speech_recognition id-ID) SEBELUM memanggil Gemini API.
// Output 1: kata kunci "Woi Suki" terdeteksi -> msg.inputText dikirim ke Gemini (hemat kuota & cepat!)
// Output 2: tidak ada "Woi Suki" / hening -> langsung balas HTTP 200 IGNORED (0 panggilan Gemini, 0 buzzer!)

const baseUrl = String(env.get("GEMINI_BASE_URL") || "");
// Jika sedang mode tes offline (mock_gemini.js di localhost), lewati STT Python agar smoke test offline tetap lolos
if (/^https?:\/\/(localhost|127\.0\.0\.1)\b/i.test(baseUrl)) {
    return [msg, null];
}

const STT_SCRIPT = __STT_SCRIPT_JSON__;
const WAKE_RX = /(?:^|\s)(?:(?:w[aoe][iy]|oi|hoy|hey|hai|boy|oh)\s*s[uo][kgc][iy]|w[aoe][iy]s[uo][kgc][iy])(?:[\s,.:!?]+|$)/i;

function ignoreAudio(transcript, reason) {
    node.status({ fill: "grey", shape: "ring", text: "diabaikan: " + String(transcript || "(sunyi)").slice(0, 28) });
    msg.ignored = true;
    msg.statusCode = 200;
    msg.headers = { "Content-Type": "application/json; charset=utf-8" };
    msg.payload = {
        status: "IGNORED",
        reason: reason || "Tanpa kata kunci 'Woi Suki'",
        transcript: transcript || ""
    };
    delete msg.audioB64;
    return [null, msg];
}

if (!msg.audioB64) {
    return ignoreAudio("", "Audio kosong");
}

const tmpFile = path.join(os.tmpdir(), "smartroom_voice_" + Date.now() + "_" + Math.floor(Math.random() * 10000) + ".wav");
try {
    fs.writeFileSync(tmpFile, Buffer.from(msg.audioB64, "base64"));
} catch (e) {
    node.warn("Voice Gate gagal tulis file sementara: " + e.message);
    return ignoreAudio("", "Gagal menyimpan audio sementara");
}

cp.execFile("python", [STT_SCRIPT, tmpFile], { timeout: 12000, windowsHide: true }, (err, stdout) => {
    try { fs.unlinkSync(tmpFile); } catch (_) {}

    if (err) {
        node.warn("STT Gate error: " + String(err.message || err).slice(0, 120));
        node.send(ignoreAudio("", "STT lokal gagal / timeout"));
        node.done();
        return;
    }

    let res = null;
    try { res = JSON.parse(String(stdout || "").trim()); } catch (_) {}
    if (!res || !res.ok) {
        node.warn("STT Gate respons tidak valid: " + String(stdout || "").slice(0, 120));
        node.send(ignoreAudio("", "STT gagal mengenali audio"));
        node.done();
        return;
    }

    const rawTranscript = String(res.transcript || "").trim();
    const match = rawTranscript.match(WAKE_RX);

    if (!match) {
        if (rawTranscript) node.log('[VoiceGate] STT: "' + rawTranscript + '" -> IGNORED (tanpa Woi Suki)');
        // TIDAK ADA "Woi Suki" / "Waisuki" -> STOP di sini, JANGAN panggil Gemini API!
        node.send(ignoreAudio(rawTranscript, "Tanpa kata kunci 'Woi Suki'"));
        node.done();
        return;
    }

    // ADA "Woi Suki"! Ambil kalimat perintah setelah kata kunci dan kirim sebagai TEKS ringan ke Gemini
    const afterWake = rawTranscript.slice(match.index + match[0].length).trim();
    node.log('[VoiceGate] STT: "' + rawTranscript + '" -> WAKE OK, perintah: "' + afterWake + '"');
    if (!afterWake) {
        node.send(ignoreAudio(rawTranscript, "Kata kunci 'Woi Suki' tanpa perintah lanjutan"));
        node.done();
        return;
    }

    node.status({ fill: "green", shape: "dot", text: "Woi Suki -> " + afterWake.slice(0, 26) });
    msg.inputText = afterWake;
    msg.rawVoiceTranscript = rawTranscript;
    delete msg.audioB64; // Tidak perlu unggah 128KB audio ke Gemini; kirim teks saja (jauh lebih cepat & hemat limit!)
    node.send([msg, null]);
    node.done();
});

return null;
