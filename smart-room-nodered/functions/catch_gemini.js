// FUNCTION NODE: Gemini Network Error
// Dipanggil oleh node "catch" kalau http request ke Gemini gagal total (internet mati, DNS, timeout).
const m = (msg.error && msg.error.message) ? msg.error.message : "unknown";
msg.payload = { __error: "Tidak bisa menghubungi Gemini: " + String(m).slice(0, 120) };
return msg;
