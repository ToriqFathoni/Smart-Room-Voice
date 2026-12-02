// FUNCTION NODE: Blynk Push Event
// Mengirim event ke Blynk (-> push notifikasi di HP). Event Code harus dibuat dulu di Blynk Template.
const token = env.get("BLYNK_TOKEN");
if (!token) return null;
const host = env.get("BLYNK_HOST") || "blynk.cloud";
const code = env.get("BLYNK_EVENT_CODE") || "rule_triggered";
return {
    method: "GET",
    url: "https://" + host + "/external/api/logEvent?token=" + encodeURIComponent(token) +
         "&code=" + encodeURIComponent(code) + "&description=" + encodeURIComponent(String(msg.blynkDesc || "Rule tereksekusi").slice(0, 120)),
    blynkKind: "event",
    payload: ""
};
