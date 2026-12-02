// FUNCTION NODE: Log History   (Outputs: 5)
// Masukan: msg.entry = {sumber, transkrip, hasil, detail, ...metadata}
// 0: riwayat lengkap (array) | 1: teks transkripsi terakhir | 2: teks detail terakhir | 3: teks status terakhir | 4: notifikasi toast
const e = msg.entry;
if (!e) return null;

const waktu = new Date().toLocaleTimeString("en-GB", { hour12: false, timeZone: "Asia/Jakarta" });
const seq = (flow.get("historySeq") || 0) + 1;
flow.set("historySeq", seq);

const hist = flow.get("history") || [];
hist.unshift({
    id: seq,
    waktu: waktu,
    sumber: e.sumber || "?",
    transkrip: e.transkrip || "-",
    hasil: e.hasil,
    detail: e.detail || "",
    topic: e.topic || null,
    target: e.target || null,
    action: e.action || null,
    mode: e.mode || null,
    kondisi: e.kondisi || null,
    reason: e.reason || null,
    json: e.json || null,
    latencyMs: e.latencyMs || null
});
if (hist.length > 30) hist.length = 30;
flow.set("history", hist);

// Statistik kumulatif sesi untuk Hero Bar
const stats = flow.get("sessionStats") || { total: 0, accepted: 0, rejected: 0, rulesFired: 0 };
stats.total += 1;
if (e.hasil === "DITERIMA") stats.accepted += 1;
else if (e.hasil === "DITOLAK" || e.hasil === "ESP32 ERROR") stats.rejected += 1;
else if (e.hasil === "RULE JALAN") stats.rulesFired += 1;
flow.set("sessionStats", stats);

const colors = { "DITERIMA": "#059669", "RULE JALAN": "#2563eb", "DITOLAK": "#c62828", "ESP32 ERROR": "#c62828" };

return [
    { payload: hist },
    { payload: e.transkrip || "-" },
    { payload: e.detail || "-" },
    { payload: e.hasil + " (" + waktu + ")" },
    { payload: e.hasil + ": " + (e.transkrip ? '"' + e.transkrip + '" -> ' : "") + (e.detail || ""),
      topic: "Smart Room", color: colors[e.hasil] || "#1565c0" }
];
