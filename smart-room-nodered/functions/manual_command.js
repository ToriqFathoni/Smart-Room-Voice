// FUNCTION NODE: Manual Command
// Tombol dashboard mengirim payload string "target|action" atau "ac|turn_on|24".
// Tetap melewati Validator supaya satu jalur keamanan untuk semua sumber.
const p = String(msg.payload || "").split("|");
if (p.length < 2 || p.length > 3) return null;
const payload = { action: p[1], target: p[0], mode: "immediate", trigger_type: null, comparator: null, trigger_value: null };
let label = "Tombol: " + p[0] + " " + p[1];
if (p.length === 3 && p[2] !== "") {
    payload.ac_temp = Number(p[2]);
    label += " (" + p[2] + "°C)";
}
return {
    source: "tombol-dashboard",
    inputText: label,
    payload: payload
};
