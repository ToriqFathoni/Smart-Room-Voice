// FUNCTION NODE: Normalize Audio (HTTP /api/voice)   (Outputs: 2)
// ESP32 mengirim body mentah WAV (Content-Type: audio/wav).  Output 2 = error 400.
const b = msg.payload;
function err(reason) {
    msg.statusCode = 400;
    msg.headers = { "Content-Type": "application/json" };
    msg.payload = { status: "ERROR", reason: reason };
    return [null, msg];
}
if (!Buffer.isBuffer(b))   return err("Body harus berupa data biner WAV (Content-Type: audio/wav)");
if (b.length < 1000)       return err("Audio terlalu pendek / kosong (" + b.length + " byte)");
if (b.length > 4000000)    return err("Audio terlalu besar (" + b.length + " byte), maksimal 4 MB");
if (b.toString("ascii", 0, 4) !== "RIFF" || b.toString("ascii", 8, 12) !== "WAVE")
    return err("Header WAV tidak valid (harus diawali RIFF....WAVE)");

node.status({ fill: "blue", shape: "dot", text: "audio " + b.length + " byte" });
msg.source = "suara-esp32";
msg.audioBytes = b.length;
msg.mimeType = "audio/wav";
msg.audioB64 = b.toString("base64");
msg.payload = "";
return [msg, null];
