// FUNCTION NODE: Rules Mirror
// Menyimpan salinan rule yang DIPUBLISH Node-RED (untuk tampilan dashboard). Rule asli ada di ESP32.
if (msg.topic !== "room/rules/new" || !msg.cmd) return null;
const c = msg.cmd;
const rules = flow.get("rules") || [];
const kondisi = c.trigger_type + " " + c.comparator + " " + c.trigger_value;

if (!rules.some(r => r.target === c.target && r.aksi === c.action && r.kondisi === kondisi)) {
    const waktu = new Date().toLocaleTimeString("en-GB", { hour12: false, timeZone: "Asia/Jakarta" });
    rules.push({
        target: c.target,
        aksi: c.action,
        kondisi: kondisi,
        trigger_type: c.trigger_type,
        comparator: c.comparator,
        trigger_value: c.trigger_value,
        dibuat: waktu
    });
    if (rules.length > 10) rules.shift();      // ESP32 menyimpan maks 10 rule
}
flow.set("rules", rules);
return { payload: rules };
