// FUNCTION NODE: Blynk Handle   (Outputs: 3)
// 0: perintah switch -> Validator | 1: teks V3 -> Gemini | 2: reset V3 -> kembali ke http Blynk
if (msg.blynkKind !== "poll") return null;     // abaikan balasan 'event' / 'clear'

if (msg.statusCode !== 200 || !msg.payload || typeof msg.payload !== "object") {
    node.status({ fill: "red", shape: "ring", text: "Blynk error " + msg.statusCode });
    return null;
}
node.status({ fill: "green", shape: "dot", text: "polling OK" });

const d = msg.payload;
const last = flow.get("blynkLast");
flow.set("blynkLast", { v0: d.v0, v1: d.v1, v2: d.v2 });

const cmds = [];
if (last) {      // polling pertama hanya mencatat kondisi awal, tidak mengeksekusi
    [["v0", "lampu"], ["v1", "kipas"], ["v2", "ac"]].forEach(([pin, target]) => {
        if (d[pin] !== undefined && d[pin] !== last[pin]) {
            cmds.push({
                source: "blynk-switch",
                inputText: "Blynk " + pin + " -> " + target,
                payload: { action: String(d[pin]) === "1" ? "turn_on" : "turn_off", target: target, mode: "immediate",
                           trigger_type: null, comparator: null, trigger_value: null }
            });
        }
    });
}

let textMsg = null, clearMsg = null;
const txt = String(d.v3 || "").trim();
if (txt) {
    textMsg = { source: "blynk-teks", inputText: txt };
    const token = env.get("BLYNK_TOKEN"), host = env.get("BLYNK_HOST") || "blynk.cloud";
    clearMsg = { method: "GET", url: "https://" + host + "/external/api/update?token=" + encodeURIComponent(token) + "&v3=", blynkKind: "clear", payload: "" };
}
return [cmds.length ? cmds : null, textMsg, clearMsg];
