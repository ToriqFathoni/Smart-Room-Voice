// FUNCTION NODE: HTTP Reply
// Membalas request HTTP (ESP32 /api/voice atau /api/text). Tombol dashboard tidak punya msg.res -> diabaikan.
if (!msg.res) return null;
if (msg.ignored) {
    msg.statusCode = 200;
    msg.headers = { "Content-Type": "application/json; charset=utf-8" };
    msg.payload = { status: "IGNORED", reason: msg.rejectReason || "Tanpa kata kunci 'Woi Suki'", transcript: msg.transcript || "" };
    return msg;
}
const ok = msg.entry && msg.entry.hasil === "DITERIMA";

msg.statusCode = ok ? 200 : 422;
msg.headers = { "Content-Type": "application/json; charset=utf-8" };   // WAJIB reset: header lama berasal dari Gemini
msg.payload = ok
    ? { status: "ACCEPTED", transcript: msg.transcript, command: msg.cmd, topic: msg.topic }
    : { status: "REJECTED", reason: msg.rejectReason || "ditolak", transcript: msg.transcript };
return msg;
