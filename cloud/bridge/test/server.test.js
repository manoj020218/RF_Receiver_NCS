"use strict";
// End to end over a real MQTT broker (aedes in-process) and the HTTP API.
const test = require("node:test");
const assert = require("node:assert");
const net = require("node:net");
const os = require("node:os");
const path = require("node:path");
const fs = require("node:fs");
const mqtt = require("mqtt");
const { start } = require("../src/server");

const BASE = "jenixone/v1/default/unassigned/JNX-RFNC-C3-01/JNX-RFNC-04C8";
const once = (emitter, ev) => new Promise((res) => emitter.once(ev, (...args) => res(args)));
const wait = (ms) => new Promise((res) => setTimeout(res, ms));

test("receiver event -> bridge, phone attend -> receiver command", async () => {
  const aedes = require("aedes");
  const broker = aedes.createBroker ? await aedes.createBroker() : aedes();
  const tcp = net.createServer(broker.handle);
  await new Promise((r) => tcp.listen(0, "127.0.0.1", r));
  const mqttPort = tcp.address().port;
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "scs-"));

  const app = start({
    PORT: "0", MQTT_URL: `mqtt://127.0.0.1:${mqttPort}`, MOSQUITTO_MODE: "off",
    DATA_FILE: path.join(dir, "data.json"),
  });
  await once(app.client, "connect");
  await wait(100);
  const api = async (p, body, key) => {
    const r = await fetch(`http://127.0.0.1:${app.server.address().port}/cloud${p}`, {
      method: "POST",
      headers: { "content-type": "application/json", ...(key ? { authorization: `Bearer ${key}` } : {}) },
      body: JSON.stringify(body),
    });
    return { status: r.status, body: await r.json() };
  };

  const link = await api("/v1/link", { deviceId: "JNX-RFNC-04C8", phoneId: "p1", fcmToken: "t1" });
  assert.equal(link.status, 200);
  const key = link.body.deviceKey;

  const receiver = mqtt.connect(`mqtt://127.0.0.1:${mqttPort}`, {
    clientId: "jnx-rfnc-JNX-RFNC-04C8",
    will: { topic: `${BASE}/status`, payload: "offline", retain: true, qos: 1 },
  });
  await once(receiver, "connect");
  receiver.subscribe(`${BASE}/command`);
  receiver.publish(`${BASE}/status`, "online", { retain: true, qos: 1 });
  await wait(200);
  assert.equal((await api("/v1/status", { deviceId: "JNX-RFNC-04C8" }, key)).body.state, "linked");

  receiver.publish(`${BASE}/event`, JSON.stringify({
    deviceId: "JNX-RFNC-04C8", eventType: "call_activated", payload: { callId: "c1", bedId: "Bathroom", buttonType: 1 },
  }), { qos: 1 });
  await wait(200);
  const st = await api("/v1/status", { deviceId: "JNX-RFNC-04C8" }, key);
  assert.equal(st.body.openCalls[0].what, "SOS");
  assert.equal(st.body.online, true);

  const got = once(receiver, "message");
  assert.equal((await api("/v1/attend", { deviceId: "JNX-RFNC-04C8", callId: "c1" }, key)).status, 200);
  const [topic, payload] = await got;
  assert.equal(topic, `${BASE}/command`);
  assert.equal(JSON.parse(payload).command, "attend_call");

  assert.equal((await api("/v1/status", { deviceId: "JNX-RFNC-04C8" }, "wrong")).status, 403);

  receiver.end(true);
  await app.stop();
  await new Promise((r) => broker.close(r));
  tcp.close();
});
