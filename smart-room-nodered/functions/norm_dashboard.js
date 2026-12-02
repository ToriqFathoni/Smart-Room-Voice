// FUNCTION NODE: Normalize Text (Dashboard)
const t = String(msg.payload || "").trim();
if (!t) return null;
return { source: "dashboard-teks", inputText: t };
