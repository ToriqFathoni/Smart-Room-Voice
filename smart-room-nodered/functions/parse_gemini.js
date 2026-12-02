// FUNCTION NODE: Parse Gemini Response   (Outputs: 2)
// Output 1: hasil (atau {__error}) -> Validator
// Output 2: retry -> kembali ke node "Gemini API" (maksimal 1x)
function fail(reason, retryable) {
    if (retryable && (msg.retryCount || 0) < 1) {
        msg.retryCount = (msg.retryCount || 0) + 1;
        msg.headers = msg.reqHeaders;
        msg.payload = msg.geminiBody;
        node.warn("Gemini gagal (" + reason + ") -> retry ke-" + msg.retryCount);
        return [null, msg];
    }
    msg.payload = { __error: reason };
    return [msg, null];
}

const body = msg.payload;

if (msg.statusCode !== 200) {
    let detail = "";
    if (body && body.error && body.error.message) detail = ": " + String(body.error.message).slice(0, 140);
    const retryable = msg.statusCode === 429 || msg.statusCode >= 500;
    return fail("Gemini HTTP " + msg.statusCode + detail, retryable);
}

const cand  = body && body.candidates && body.candidates[0];
const parts = (cand && cand.content && cand.content.parts) || [];
const text  = parts.filter(p => !p.thought && typeof p.text === "string").map(p => p.text).join("").trim();

if (!text) {
    const blocked = body && body.promptFeedback && body.promptFeedback.blockReason;
    return fail("Respons Gemini kosong" + (blocked ? " (diblokir: " + blocked + ")" : ""), true);
}

const cleaned = text.replace(/^```(?:json)?\s*/i, "").replace(/\s*```$/, "");
let obj;
try { obj = JSON.parse(cleaned); } catch (e) { return fail("Output Gemini bukan JSON valid", true); }
if (Array.isArray(obj)) obj = obj[0];
if (!obj || typeof obj !== "object") return fail("Output Gemini bukan objek JSON", true);

msg.rawGemini = text;
msg.geminiMs  = Date.now() - (msg.requestedAt || Date.now());
msg.payload   = obj;
delete msg.geminiBody;          // sudah tidak perlu
delete msg.reqHeaders;          // jangan biarkan API key ikut terbawa di msg
return [msg, null];
