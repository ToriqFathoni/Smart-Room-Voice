// FUNCTION NODE: Blynk Poll (dipicu inject tiap 3 detik)
// Aktif hanya jika BLYNK_TOKEN di-set. Membaca V0=lampu, V1=kipas, V2=ac (switch), V3=teks perintah.
const token = env.get("BLYNK_TOKEN");
if (!token) return null;
const host = env.get("BLYNK_HOST") || "blynk.cloud";
return {
    method: "GET",
    url: "https://" + host + "/external/api/get?token=" + encodeURIComponent(token) + "&v0&v1&v2&v3",
    blynkKind: "poll",
    payload: ""
};
