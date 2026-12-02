// FUNCTION NODE: UI Action Router   (Outputs: 3)
// Memisahkan aksi dari antarmuka Dashboard 3-kolom ke jalur pipeline Node-RED:
// 0: teks perintah -> Normalize Teks (Dashboard) -> Gemini -> Validator
// 1: toggle perangkat manual ("target|action") -> Manual Command -> Validator
// 2: hapus semua rule -> Clear Rules -> MQTT room/rules/clear
const p = msg.payload;
if (!p || typeof p !== "object") return null;

if (p.uiAction === "command" && typeof p.text === "string" && p.text.trim()) {
    return [{ payload: p.text.trim() }, null, null];
}
if (p.uiAction === "manual" && typeof p.command === "string" && p.command.includes("|")) {
    return [null, { payload: p.command }, null];
}
if (p.uiAction === "clear_rules") {
    return [null, null, { payload: "clear" }];
}
return null;
