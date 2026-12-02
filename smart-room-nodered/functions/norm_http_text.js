// FUNCTION NODE: Normalize Text (HTTP /api/text)   (Outputs: 2)
// Body JSON: {"text":"matikan lampu"}.  Output 2 = error 400 langsung ke http response.
const t = msg.payload && typeof msg.payload.text === "string" ? msg.payload.text.trim() : "";
if (!t) {
    msg.statusCode = 400;
    msg.headers = { "Content-Type": "application/json" };
    msg.payload = { status: "ERROR", reason: 'Body harus JSON: {"text":"..."}' };
    return [null, msg];
}
msg.source = "http-teks";
msg.inputText = t;
return [msg, null];
