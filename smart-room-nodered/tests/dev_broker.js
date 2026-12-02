#!/usr/bin/env node
/**
 * Broker MQTT mini (Aedes) untuk development kalau Mosquitto belum terpasang.
 * Jalankan: cd tests && npm install && node dev_broker.js     (port 1883, tanpa autentikasi)
 */
const aedes = require("aedes")();
const net = require("net");
const server = net.createServer(aedes.handle);
server.listen(1883, "0.0.0.0", () => console.log("Dev MQTT broker (Aedes) di port 1883"));
aedes.on("client", c => console.log("[broker] client connect:", c.id));
aedes.on("publish", (p, c) => { if (c && !p.topic.startsWith("$SYS")) console.log("[broker]", p.topic, p.payload.toString().slice(0, 120)); });
