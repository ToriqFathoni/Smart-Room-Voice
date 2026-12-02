// FUNCTION NODE: Prepare Reject   (Outputs: 2)
// Output 1: sinyal error ke ESP32 (Buzzer peringatan) -> mqtt out  topic room/alert/rejected
// Output 2: msg lengkap -> [history, http reply]
if (msg.ignored) {
    // Audio tanpa kata kunci "Woi Suki" -> abaikan diam-diam tanpa bunyikan buzzer atau log security merah
    return [null, msg];
}

const reason = msg.rejectReason || "ditolak";
node.warn("REJECTED [" + (msg.source || "?") + "] \"" + (msg.transcript || "") + "\" -> " + reason);

msg.entry = {
    sumber: msg.source || "?",
    transkrip: msg.transcript || "",
    hasil: "DITOLAK",
    detail: reason + (msg.rawSummary ? "  | Gemini: " + msg.rawSummary : ""),
    topic: "room/alert/rejected",
    reason: reason,
    json: msg.rawSummary || null,
    latencyMs: typeof msg.geminiMs === "number" ? msg.geminiMs : null
};

const alert = { topic: "room/alert/rejected", payload: { reason: reason, transcript: msg.transcript || "" }, qos: 1, retain: false };
return [alert, msg];
