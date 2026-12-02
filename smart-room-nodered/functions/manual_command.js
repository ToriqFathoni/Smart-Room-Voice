// FUNCTION NODE: Manual Command
// Tombol dashboard mengirim payload string "target|action", contoh "lampu|turn_on".
// Tetap melewati Validator supaya satu jalur keamanan untuk semua sumber.
const p = String(msg.payload || "").split("|");
if (p.length !== 2) return null;
return {
    source: "tombol-dashboard",
    inputText: "Tombol: " + p[0] + " " + p[1],
    payload: { action: p[1], target: p[0], mode: "immediate", trigger_type: null, comparator: null, trigger_value: null }
};
