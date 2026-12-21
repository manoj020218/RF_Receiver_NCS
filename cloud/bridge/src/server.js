"use strict";
// Entry point: settings from the environment (an .env file on the server, never in the repo).
//
//   PORT=4310                      HTTP API, local only; nginx serves it as https://<site>/cloud/
//   MQTT_URL=mqtts://smartcall.jenix.in:8883   the bridge's own broker login (jenixone/v1/# access)
//   MQTT_USER=smartcall_bridge
//   MQTT_PASS=...
//   PUBLIC_BROKER_HOST=smartcall.jenix.in   what receivers are told to connect to
//   PUBLIC_BROKER_PORT=8883
//   DATA_FILE=/var/lib/smartcall-bridge/data.json
//   FIREBASE_SA=/etc/smartcall-bridge/firebase-sa.json   optional until Firebase is set up
//   MOSQUITTO_PASSWD=/etc/mosquitto/smartcall.passwd   receivers' logins (8883 listener only)
//   MOSQUITTO_MODE=on | off        off = do not touch the broker's users (local tests)

const http = require("node:http");
const fs = require("node:fs");
const mqtt = require("mqtt");
const { Store } = require("./store");
const { createPush } = require("./push");
const { createMosquitto } = require("./mosquitto");
const { createBridge, HttpError } = require("./bridge");

function loadEnvFile(file) {
  if (!file || !fs.existsSync(file)) return;
  for (const line of fs.readFileSync(file, "utf8").split(/\r?\n/)) {
    const m = line.match(/^\s*([A-Z0-9_]+)\s*=\s*(.*)\s*$/);
    if (m && process.env[m[1]] === undefined) process.env[m[1]] = m[2].replace(/^["']|["']$/g, "");
  }
}

function start(env = process.env) {
  const log = (msg) => console.log(`${new Date().toISOString()} ${msg}`);
  const store = new Store(env.DATA_FILE || "./data/data.json");
  const push = createPush(env.FIREBASE_SA, log);
  const mosquitto = createMosquitto({
    passwdFile: env.MOSQUITTO_PASSWD || "/etc/mosquitto/smartcall.passwd",
    mode: env.MOSQUITTO_MODE || "on",
    log,
  });

  const client = mqtt.connect(env.MQTT_URL || "mqtt://127.0.0.1:1883", {
    username: env.MQTT_USER || undefined,
    password: env.MQTT_PASS || undefined,
    clientId: `smartcall-bridge-${process.pid}`,
    reconnectPeriod: 5000,
  });
  client.on("connect", () => {
    log("mqtt connected");
    client.subscribe(["jenixone/v1/+/+/+/+/status", "jenixone/v1/+/+/+/+/event"], { qos: 1 });
  });
  client.on("error", (e) => log(`mqtt: ${e.message}`));
  client.on("message", (topic, payload, packet) => bridge.onMessage(topic, payload, packet.retain));

  const bridge = createBridge({
    store,
    push,
    mosquitto,
    publish: (topic, body) => client.publish(topic, body, { qos: 1 }),
    log,
    broker: { host: env.PUBLIC_BROKER_HOST || "smartcall.jenix.in", port: Number(env.PUBLIC_BROKER_PORT || 8883) },
  });
  const sweep = setInterval(() => bridge.expirePending(), 60 * 1000);

  // ---- HTTP ----
  const routes = {
    "POST /v1/link": { fn: bridge.api.link, limited: true },
    "POST /v1/invite": { fn: bridge.api.invite },
    "POST /v1/join": { fn: bridge.api.join, limited: true },
    "POST /v1/phone": { fn: bridge.api.updatePhone },
    "POST /v1/phone/remove": { fn: bridge.api.removePhone },
    "POST /v1/unlink": { fn: bridge.api.unlink },
    "POST /v1/status": { fn: bridge.api.status },
    "POST /v1/attend": { fn: bridge.api.attend },
    "POST /v1/test": { fn: bridge.api.test },
  };

  // 10 link/join attempts per address per 10 minutes (invite codes are 8 characters).
  const attempts = new Map();
  const limited = (ip) => {
    const t = Date.now();
    const list = (attempts.get(ip) || []).filter((x) => t - x < 10 * 60 * 1000);
    list.push(t);
    attempts.set(ip, list);
    return list.length > 10;
  };

  const server = http.createServer((req, res) => {
    // The app's web view (https://localhost) calls this API; auth is a bearer key, never a cookie.
    const cors = {
      "access-control-allow-origin": "*",
      "access-control-allow-methods": "GET, POST, OPTIONS",
      "access-control-allow-headers": "content-type, authorization",
      "access-control-max-age": "86400",
    };
    const send = (status, body) => {
      res.writeHead(status, { "content-type": "application/json", "cache-control": "no-store", ...cors });
      res.end(JSON.stringify(body));
    };
    if (req.method === "OPTIONS") {
      res.writeHead(204, cors);
      return res.end();
    }
    const path = req.url.split("?")[0].replace(/^\/cloud/, "").replace(/\/+$/, "");
    if (req.method === "GET" && (path === "/v1/health" || path === "")) {
      return send(200, { ok: true, mqtt: client.connected, push: push.enabled });
    }
    const route = routes[`${req.method} ${path}`];
    if (!route) return send(404, { error: "not_found" });
    const ip = String(req.headers["x-real-ip"] || req.socket.remoteAddress || "");
    if (route.limited && limited(ip)) return send(429, { error: "too_many_attempts" });

    let raw = "";
    req.setEncoding("utf8");
    req.on("data", (chunk) => {
      raw += chunk;
      if (raw.length > 8192) req.destroy();
    });
    req.on("end", async () => {
      let body;
      try { body = raw ? JSON.parse(raw) : {}; } catch { return send(400, { error: "bad_json" }); }
      const key = String(req.headers.authorization || "").replace(/^Bearer\s+/i, "") || null;
      try {
        send(200, await route.fn(body, key));
      } catch (e) {
        if (e instanceof HttpError) return send(e.status, { error: e.code });
        log(`error ${path}: ${e.stack || e.message}`);
        send(500, { error: "server_error" });
      }
    });
  });

  const port = Number(env.PORT || 4310);
  server.listen(port, env.HOST || "127.0.0.1", () => log(`http on ${port}`));

  const stop = () => new Promise((resolve) => {
    clearInterval(sweep);
    bridge.stop();
    store.flush();
    client.end(true);
    server.close(() => resolve());
  });
  return { server, client, store, stop };
}

if (require.main === module) {
  loadEnvFile(process.env.ENV_FILE || "/etc/smartcall-bridge/.env");
  const app = start();
  const quit = () => app.stop().then(() => process.exit(0));
  process.on("SIGTERM", quit);
  process.on("SIGINT", quit);
}

module.exports = { start };
