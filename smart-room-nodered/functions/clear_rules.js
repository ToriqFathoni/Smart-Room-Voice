// FUNCTION NODE: Clear Rules   (Outputs: 3)
// 0: mqtt out room/rules/clear | 1: tabel rule (kosong) | 2: history
flow.set("rules", []);
return [
    { topic: "room/rules/clear", payload: "clear", qos: 1, retain: false },
    { payload: [] },
    { entry: { sumber: "dashboard", transkrip: "", hasil: "INFO", detail: "Semua rule dihapus [room/rules/clear]" } }
];
