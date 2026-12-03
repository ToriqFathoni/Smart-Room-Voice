#!/usr/bin/env node
const aedesMod = require("aedes");
const net = require("net");

(async () => {
    const aedes = (aedesMod.Aedes && typeof aedesMod.Aedes.createBroker === "function")
        ? await aedesMod.Aedes.createBroker()
        : (typeof aedesMod.createBroker === "function" ? await aedesMod.createBroker() : aedesMod());
    const server = net.createServer(aedes.handle);
    server.listen(1883, "0.0.0.0", () => {
        console.log("Dev MQTT broker (Aedes) di port 1883");
    });
    aedes.on("client", c => console.log("[broker] client connect:", c.id));
    aedes.on("publish", (p, c) => {
        if (c && !p.topic.startsWith("$SYS")) {
            console.log("[broker]", p.topic, p.payload.toString().slice(0, 120));
        }
    });
})().catch(err => {
    console.error("[broker] gagal start:", err);
    process.exit(1);
});