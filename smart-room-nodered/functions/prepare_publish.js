// FUNCTION NODE: Prepare Publish   (Outputs: 2)
// Output 1: pesan MQTT bersih -> mqtt out
// Output 2: msg lengkap -> [rules mirror, history, ui sync, http reply]
const cmd = msg.payload;
const topic = cmd.mode === "immediate" ? "room/command/now" : "room/rules/new";

const desc = cmd.mode === "immediate"
    ? cmd.target + " -> " + cmd.action
    : "jika " + cmd.trigger_type + " " + cmd.comparator + " " + cmd.trigger_value + " maka " + cmd.target + " -> " + cmd.action;

msg.cmd   = cmd;
msg.topic = topic;
msg.entry = {
    sumber: msg.source || "?",
    transkrip: msg.transcript || "",
    hasil: "DITERIMA",
    detail: desc + "  [" + topic + "]",
    topic: topic,
    target: cmd.target,
    action: cmd.action,
    mode: cmd.mode,
    kondisi: cmd.mode === "conditional" ? (cmd.trigger_type + " " + cmd.comparator + " " + cmd.trigger_value) : null,
    json: JSON.stringify(cmd),
    latencyMs: typeof msg.geminiMs === "number" ? msg.geminiMs : null
};

return [{ topic: topic, payload: cmd, qos: 1, retain: false }, msg];
