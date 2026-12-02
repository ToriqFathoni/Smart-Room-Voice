// FUNCTION NODE: ESP32 Online Check (dipicu inject tiap 5 detik)
const last = flow.get("lastTelemetryAt");
if (!last) return { payload: "Belum ada telemetri dari ESP32" };
const s = Math.round((Date.now() - last) / 1000);
return { payload: s < 30 ? "ONLINE (telemetri " + s + " dtk lalu)" : "OFFLINE (telemetri terakhir " + s + " dtk lalu)" };
