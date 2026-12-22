"use strict";
const test = require("node:test");
const assert = require("node:assert");
const os = require("node:os");
const path = require("node:path");
const fs = require("node:fs");
const { createBridge } = require("../src/bridge");
const { Store } = require("../src/store");

const BASE = "jenixone/v1/default/unassigned/JNX-RFNC-C3-01/JNX-RFNC-04C8";

function setup() {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "scb-"));
  const store = new Store(path.join(dir, "data.json"));
  const pushes = [];
  const published = [];
  const users = new Map();
  let t = 1_000_000;
  const bridge = createBridge({
    store,
    push: { enabled: true, send: async (tokens, data) => { pushes.push({ tokens, data }); return { dead: tokens.filter((x) => x === "dead") }; } },
    mosquitto: { setUser: async (u, p) => users.set(u, p), removeUser: async (u) => users.delete(u) },
    publish: (topic, body) => published.push({ topic, body: JSON.parse(body) }),
    log: () => undefined,
    broker: { host: "smartcall.jenix.in", port: 8883 },
    now: () => t,
  });
  return { bridge, store, pushes, published, users, advance: (ms) => (t += ms) };
}

const phone = (n) => ({ phoneId: `p${n}`, fcmToken: `tok${n}`, phoneName: `Phone ${n}` });
const msg = (b, suffix, obj, retained = false) =>
  b.onMessage(`${BASE}/${suffix}`, Buffer.from(typeof obj === "string" ? obj : JSON.stringify(obj)), retained);

async function linked(s) {
  const r = await s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", receiverName: "Mom", ...phone(1) });
  msg(s.bridge, "status", "online");
  return r;
}

test("link gives the receiver its own broker login and becomes active when it connects", async () => {
  const s = setup();
  const r = await s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", receiverName: "Mom", ...phone(1) });
  assert.equal(r.state, "pending");
  assert.equal(r.mqtt.username, "JNX-RFNC-04C8");
  assert.equal(r.mqtt.port, 8883);
  assert.equal(s.users.get("JNX-RFNC-04C8"), r.mqtt.password);
  // a retained "online" from an earlier session does not prove the new login
  msg(s.bridge, "status", "online", true);
  assert.equal(s.store.devices["JNX-RFNC-04C8"].state, "pending");
  msg(s.bridge, "status", "online");
  assert.equal(s.store.devices["JNX-RFNC-04C8"].state, "linked");
  assert.equal(s.pushes.at(-1).data.kind, "linked");
});

test("a linked receiver cannot be taken over without its key", async () => {
  const s = setup();
  const r = await linked(s);
  // online with its owner: nobody else can link it (see the takeover test for a reset one)
  await assert.rejects(s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", ...phone(9) }), { code: "linked_elsewhere" });
  await assert.rejects(s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", ...phone(9) }, "guess"), { code: "linked_elsewhere" });
  const again = await s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", ...phone(1) }, r.deviceKey);
  assert.equal(again.deviceKey, r.deviceKey);
  assert.notEqual(again.mqtt.password, r.mqtt.password);
});

test("a reset receiver passed on: the new owner takes over, old phones are dropped", async () => {
  const s = setup();
  const old = await linked(s);
  // While the receiver is online with its owner nobody else can link it.
  await assert.rejects(s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", ...phone(9) }), { code: "linked_elsewhere" });
  // Factory reset: the receiver drops off (last will).
  msg(s.bridge, "status", "offline");
  const fresh = await s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", receiverName: "Shop", ...phone(9) });
  assert.equal(fresh.state, "pending");
  assert.notEqual(fresh.deviceKey, old.deviceKey);
  // Until the receiver connects with the new login, the old owner keeps everything.
  assert.equal((await s.bridge.api.status({ deviceId: "JNX-RFNC-04C8" }, old.deviceKey)).state, "linked");
  assert.equal((await s.bridge.api.status({ deviceId: "JNX-RFNC-04C8" }, fresh.deviceKey)).state, "pending");
  msg(s.bridge, "status", "online");
  const d = s.store.devices["JNX-RFNC-04C8"];
  assert.deepEqual(d.phones.map((p) => p.id), ["p9"]);
  assert.equal(d.name, "Shop");
  assert.throws(() => s.bridge.api.status({ deviceId: "JNX-RFNC-04C8" }, old.deviceKey), { code: "not_linked" });
  assert.equal(s.bridge.api.status({ deviceId: "JNX-RFNC-04C8" }, fresh.deviceKey).state, "linked");
  // A call now rings only the new owner's phone.
  msg(s.bridge, "event", { deviceId: "JNX-RFNC-04C8", eventType: "call_activated", payload: { callId: "c1", buttonType: 1 } });
  assert.deepEqual(s.pushes.at(-1).tokens, ["tok9"]);
});

test("the owner re-linking with its key cancels a pending takeover", async () => {
  const s = setup();
  const old = await linked(s);
  msg(s.bridge, "status", "offline");
  await s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", ...phone(9) });
  await s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", ...phone(1) }, old.deviceKey);
  msg(s.bridge, "status", "online");
  assert.deepEqual(s.store.devices["JNX-RFNC-04C8"].phones.map((p) => p.id), ["p1"]);
});

test("an unconfirmed link expires and can be replaced", async () => {
  const s = setup();
  await s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", ...phone(9) });
  const owner = await s.bridge.api.link({ deviceId: "JNX-RFNC-04C8", ...phone(1) });
  assert.equal(s.users.get("JNX-RFNC-04C8"), owner.mqtt.password);
  s.advance(16 * 60 * 1000);
  s.bridge.expirePending();
  assert.equal(s.store.devices["JNX-RFNC-04C8"], undefined);
  assert.equal(s.users.has("JNX-RFNC-04C8"), false);
});

test("SOS press rings every phone; attended clears it", async () => {
  const s = setup();
  const r = await linked(s);
  const code = s.bridge.api.invite({ deviceId: "JNX-RFNC-04C8" }, r.deviceKey).code;
  const j = s.bridge.api.join({ code, ...phone(2) });
  assert.equal(j.deviceKey, r.deviceKey);
  assert.throws(() => s.bridge.api.join({ code, ...phone(3) }), { code: "bad_code" });

  msg(s.bridge, "event", { deviceId: "JNX-RFNC-04C8", eventType: "call_activated", payload: { callId: "c1", bedId: "Bathroom", buttonType: 1, at: 5 } });
  const p = s.pushes.at(-1);
  assert.deepEqual(p.tokens, ["tok1", "tok2"]);
  assert.equal(p.data.kind, "call");
  assert.equal(p.data.title, "SOS");
  assert.equal(p.data.body, "Bathroom · Mom");
  assert.equal(s.bridge.api.status({ deviceId: "JNX-RFNC-04C8" }, r.deviceKey).openCalls.length, 1);

  s.bridge.api.attend({ deviceId: "JNX-RFNC-04C8", callId: "c1", attendedBy: "Ravi" }, r.deviceKey);
  const cmd = s.published.at(-1);
  assert.equal(cmd.topic, `${BASE}/command`);
  assert.equal(cmd.body.command, "attend_call");
  assert.equal(cmd.body.deviceId, "JNX-RFNC-04C8");
  assert.equal(cmd.body.callId, "c1");

  msg(s.bridge, "event", { deviceId: "JNX-RFNC-04C8", eventType: "call_attended", payload: { callId: "c1", attendedBy: "Ravi" } });
  assert.equal(s.pushes.at(-1).data.kind, "cleared");
  assert.equal(s.bridge.api.status({ deviceId: "JNX-RFNC-04C8" }, r.deviceKey).openCalls.length, 0);
});

test("events for another device id on the topic are ignored", async () => {
  const s = setup();
  await linked(s);
  const before = s.pushes.length;
  msg(s.bridge, "event", { deviceId: "JNX-RFNC-FFFF", eventType: "call_activated", payload: { callId: "c9" } });
  assert.equal(s.pushes.length, before);
});

test("offline for 2 minutes alerts once, back online tells the phones", async (t) => {
  t.mock.timers.enable({ apis: ["setTimeout"] });
  const s = setup();
  await linked(s);
  msg(s.bridge, "status", "offline");
  t.mock.timers.tick(60 * 1000);
  assert.notEqual(s.pushes.at(-1).data.kind, "offline");
  t.mock.timers.tick(61 * 1000);
  assert.equal(s.pushes.at(-1).data.kind, "offline");
  msg(s.bridge, "status", "online");
  assert.equal(s.pushes.at(-1).data.kind, "online");
  // a short drop does not alert
  msg(s.bridge, "status", "offline");
  t.mock.timers.tick(30 * 1000);
  msg(s.bridge, "status", "online");
  t.mock.timers.tick(200 * 1000);
  assert.equal(s.pushes.at(-1).data.kind, "online");
});

test("an open call rings again every 2 minutes, at most 5 times, until attended", async (t) => {
  t.mock.timers.enable({ apis: ["setTimeout", "setInterval"] });
  const s = setup();
  await linked(s);
  msg(s.bridge, "event", { deviceId: "JNX-RFNC-04C8", eventType: "call_activated", payload: { callId: "c5", buttonType: 1 } });
  const reminders = () => s.pushes.filter((p) => p.data.event === "call_reminder").length;
  t.mock.timers.tick(2 * 60 * 1000);
  assert.equal(reminders(), 1);
  assert.equal(s.pushes.at(-1).data.title, "SOS still waiting");
  // a repeat press does not start a second reminder series
  msg(s.bridge, "event", { deviceId: "JNX-RFNC-04C8", eventType: "call_repeated", payload: { callId: "c5", buttonType: 1, repeatCount: 2 } });
  t.mock.timers.tick(20 * 60 * 1000);
  assert.equal(reminders(), 5);
  msg(s.bridge, "event", { deviceId: "JNX-RFNC-04C8", eventType: "call_activated", payload: { callId: "c6", buttonType: 6 } });
  msg(s.bridge, "event", { deviceId: "JNX-RFNC-04C8", eventType: "call_attended", payload: { callId: "c6" } });
  t.mock.timers.tick(10 * 60 * 1000);
  assert.equal(reminders(), 5);
  s.bridge.stop();
});

test("dead phone tokens are dropped", async () => {
  const s = setup();
  const r = await linked(s);
  s.bridge.api.updatePhone({ deviceId: "JNX-RFNC-04C8", phoneId: "old", fcmToken: "dead" }, r.deviceKey);
  msg(s.bridge, "event", { deviceId: "JNX-RFNC-04C8", eventType: "call_activated", payload: { callId: "c2", buttonType: 6 } });
  await new Promise((res) => setImmediate(res));
  assert.deepEqual(s.store.devices["JNX-RFNC-04C8"].phones.map((p) => p.id), ["p1"]);
});

test("bad device ids are refused", async () => {
  const s = setup();
  await assert.rejects(s.bridge.api.link({ deviceId: "x/#", ...phone(1) }), { code: "bad_device_id" });
});
