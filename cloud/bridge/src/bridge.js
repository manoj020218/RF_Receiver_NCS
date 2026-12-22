"use strict";
// SmartCall cloud alerts.
//
// Receiver --MQTT/TLS--> broker --> this bridge --FCM--> caretaker phones
// Phone --HTTPS--> this bridge --MQTT--> receiver ("attended")
//
// Topics (firmware mqtt/MqttTopics.cpp): jenixone/v1/{tenant}/{site}/{pid}/{deviceId}/{suffix}
//   status  "online" | "offline" (broker will) | "disabled", retained
//   event   {deviceId, eventType, payload:{callId, remoteName, bedId, buttonType, ...}}
//   command {deviceId, command:"attend_call", commandId, callId, attendedBy}
//
// Linking: the first phone links a receiver and gets a device key plus broker login for the
// receiver, which the phone hands to the receiver over the local network. The link only becomes
// active once the receiver itself connects with that login (proof the phone is next to the real
// receiver). More caretakers join with a short invite code from a linked phone.

const crypto = require("node:crypto");

const DEVICE_ID = /^[A-Z0-9][A-Z0-9-]{3,31}$/;
const PENDING_MS = 15 * 60 * 1000;
const INVITE_MS = 15 * 60 * 1000;
const OFFLINE_ALERT_MS = 2 * 60 * 1000;
const MAX_PHONES = 10;
// An open call rings the caretakers again every 2 minutes, at most 5 times, until attended.
const REMINDER_MS = 2 * 60 * 1000;
const MAX_REMINDERS = 5;
const INVITE_ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

const BUTTON = {
  1: "SOS", 2: "Help needed", 3: "Service", 4: "Food", 5: "Water", 6: "Bathroom help",
  7: "Housekeeping", 8: "Call", 10: "Bill", 11: "Room service", 12: "Laundry", 13: "Waiter",
  14: "Tea / coffee", 15: "Medicine",
};

const sha256 = (s) => crypto.createHash("sha256").update(s).digest("hex");
const randomKey = (bytes = 24) => crypto.randomBytes(bytes).toString("base64url");
const clip = (v, n) => String(v ?? "").slice(0, n);

class HttpError extends Error {
  constructor(status, code, message) {
    super(message || code);
    this.status = status;
    this.code = code;
  }
}

function createBridge({ store, push, mosquitto, publish, log, broker, now = () => Date.now() }) {
  const offlineTimers = new Map();
  const reminders = new Map(); // deviceId/callId -> timer
  const openCalls = new Map(); // deviceId -> Map(callId -> call)
  // Invite codes stay in memory only: each carries the receiver's key for the joining phone.
  const invites = new Map(); // code -> {deviceId, key, expires}

  // ---------- helpers ----------
  const device = (id) => store.devices[id];

  function requireDeviceId(id) {
    if (typeof id !== "string" || !DEVICE_ID.test(id)) throw new HttpError(400, "bad_device_id");
    return id;
  }

  function keyMatches(hash, key) {
    if (!hash || !key || typeof key !== "string") return false;
    const a = Buffer.from(hash, "hex");
    const b = Buffer.from(sha256(key), "hex");
    return a.length === b.length && crypto.timingSafeEqual(a, b);
  }

  function authorize(id, key) {
    const d = device(requireDeviceId(id));
    if (!d || !keyMatches(d.keyHash, key)) throw new HttpError(403, "not_linked");
    return d;
  }

  function phoneFrom(body) {
    const id = clip(body.phoneId, 64);
    const token = clip(body.fcmToken, 4096);
    if (!id || !token) throw new HttpError(400, "phone_required");
    return { id, token, name: clip(body.phoneName, 40) || "Phone", addedAt: now() };
  }

  function upsertPhone(d, phone) {
    const others = (d.phones || []).filter((p) => p.id !== phone.id && p.token !== phone.token);
    if (others.length >= MAX_PHONES) throw new HttpError(409, "too_many_phones");
    d.phones = [...others, phone];
  }

  async function sendToPhones(d, data, ttlSec) {
    const tokens = (d.phones || []).map((p) => p.token);
    if (!tokens.length) return;
    try {
      const { dead } = await push.send(tokens, { deviceId: d.deviceId, receiverName: d.name || "", ...data }, ttlSec);
      if (dead.length) {
        d.phones = d.phones.filter((p) => !dead.includes(p.token));
        store.save();
      }
    } catch (e) {
      log(`push failed for ${d.deviceId}: ${e.message}`);
    }
  }

  function brokerLogin(id, password) {
    return { host: broker.host, port: broker.port, username: id, password };
  }

  function expirePending() {
    const t = now();
    for (const [id, d] of Object.entries(store.devices)) {
      if (d.state === "pending" && t - d.pendingAt > PENDING_MS) {
        delete store.devices[id];
        mosquitto.removeUser(id).catch(() => undefined);
        log(`link expired: ${id}`);
      }
    }
    for (const [code, inv] of invites) if (t > inv.expires) invites.delete(code);
    store.save();
  }

  // ---------- HTTP API ----------
  async function link(body, key) {
    const id = requireDeviceId(body.deviceId);
    const phone = phoneFrom(body);
    let d = device(id);
    if (d && d.state === "linked" && !keyMatches(d.keyHash, key)) {
      // A receiver that was factory reset and passed on (sold, given to another family):
      // a new phone may link it while it is offline (a reset receiver has no broker login).
      // Nothing changes for the old phones until the receiver itself connects with the new
      // login - only someone holding the receiver can do that - then they are dropped.
      if (d.status === "online") throw new HttpError(409, "linked_elsewhere");
      const deviceKey = randomKey();
      const password = randomKey(18);
      await mosquitto.setUser(id, password);
      d.takeover = { keyHash: sha256(deviceKey), name: clip(body.receiverName, 40) || d.name || "", phones: [], at: now() };
      upsertPhone(d.takeover, phone);
      store.save();
      log(`takeover pending: ${id}`);
      return { deviceId: id, deviceKey, state: "pending", mqtt: brokerLogin(id, password) };
    }
    if (d && d.takeover) delete d.takeover;   // the owner re-linked with its own key
    const deviceKey = d && d.state === "linked" ? key : randomKey();
    const password = randomKey(18);
    await mosquitto.setUser(id, password);
    if (!d || d.state !== "linked") {
      d = { deviceId: id, state: "pending", pendingAt: now(), phones: [] };
      store.devices[id] = d;
    }
    d.keyHash = sha256(deviceKey);
    d.name = clip(body.receiverName, 40) || d.name || "";
    upsertPhone(d, phone);
    store.save();
    log(`link ${d.state}: ${id}`);
    return { deviceId: id, deviceKey, state: d.state, mqtt: brokerLogin(id, password) };
  }

  function invite(body, key) {
    const d = authorize(body.deviceId, key);
    if (d.state !== "linked") throw new HttpError(409, "not_confirmed");
    let code;
    do {
      code = Array.from(crypto.randomBytes(8), (b) => INVITE_ALPHABET[b % INVITE_ALPHABET.length]).join("");
    } while (invites.has(code));
    invites.set(code, { deviceId: d.deviceId, key, expires: now() + INVITE_MS });
    return { code, expiresInSec: INVITE_MS / 1000 };
  }

  function join(body) {
    const code = clip(body.code, 16).toUpperCase().replace(/[^A-Z0-9]/g, "");
    const inv = invites.get(code);
    if (!inv || now() > inv.expires) throw new HttpError(404, "bad_code");
    const d = device(inv.deviceId);
    if (!d || d.state !== "linked" || d.keyHash !== sha256(inv.key)) throw new HttpError(404, "bad_code");
    invites.delete(code);
    upsertPhone(d, phoneFrom(body));
    store.save();
    // Every phone of a receiver shares one key, so the joining phone gets the inviter's key.
    return { deviceId: d.deviceId, receiverName: d.name || "", deviceKey: inv.key, state: d.state };
  }

  function updatePhone(body, key) {
    const d = authorize(body.deviceId, key);
    upsertPhone(d, phoneFrom(body));
    store.save();
    return { ok: true };
  }

  function removePhone(body, key) {
    const d = authorize(body.deviceId, key);
    const id = clip(body.phoneId, 64);
    d.phones = (d.phones || []).filter((p) => p.id !== id);
    store.save();
    return { ok: true, phones: d.phones.length };
  }

  async function unlink(body, key) {
    const d = authorize(body.deviceId, key);
    delete store.devices[d.deviceId];
    openCalls.delete(d.deviceId);
    store.save();
    await mosquitto.removeUser(d.deviceId);
    return { ok: true };
  }

  function status(body, key) {
    const t = device(requireDeviceId(body.deviceId));
    if (t && t.takeover && keyMatches(t.takeover.keyHash, key)) {
      // New owner, waiting for the receiver to connect with its new login.
      return {
        deviceId: t.deviceId, receiverName: t.takeover.name, state: "pending", online: false,
        statusAt: null, phones: t.takeover.phones.map((p) => ({ id: p.id, name: p.name })),
        openCalls: [], pushEnabled: push.enabled,
      };
    }
    const d = authorize(body.deviceId, key);
    return {
      deviceId: d.deviceId,
      receiverName: d.name || "",
      state: d.state,
      online: d.status === "online",
      statusAt: d.statusAt || null,
      phones: (d.phones || []).map((p) => ({ id: p.id, name: p.name })),
      openCalls: [...(openCalls.get(d.deviceId) || new Map()).values()],
      pushEnabled: push.enabled,
    };
  }

  function attend(body, key) {
    const d = authorize(body.deviceId, key);
    if (!d.topicBase) throw new HttpError(409, "receiver_not_seen");
    if (d.status !== "online") throw new HttpError(409, "receiver_offline");
    const callId = clip(body.callId, 23);
    if (!callId) throw new HttpError(400, "call_required");
    const commandId = randomKey(9);
    publish(`${d.topicBase}/command`, JSON.stringify({
      deviceId: d.deviceId,
      command: "attend_call",
      commandId,
      callId,
      attendedBy: clip(body.attendedBy, 23) || "Phone",
    }));
    return { ok: true, commandId };
  }

  async function test(body, key) {
    const d = authorize(body.deviceId, key);
    await sendToPhones(d, { kind: "test", title: "Test alert", body: d.name || d.deviceId, at: String(Math.floor(now() / 1000)) }, 60);
    return { ok: true, phones: (d.phones || []).length, pushEnabled: push.enabled };
  }

  // ---------- MQTT ----------
  function onMessage(topic, payload, retained) {
    const parts = topic.split("/");
    if (parts.length < 7 || parts[0] !== "jenixone" || parts[1] !== "v1") return;
    const id = parts[5];
    const suffix = parts.slice(6).join("/");
    const d = device(id);
    if (!d) return;
    const topicBase = parts.slice(0, 6).join("/");
    if (d.topicBase !== topicBase) { d.topicBase = topicBase; store.save(); }

    if (suffix === "status") return onStatus(d, payload.toString("utf8").trim(), retained);
    if (suffix === "event") {
      let msg;
      try { msg = JSON.parse(payload.toString("utf8")); } catch { return; }
      if (msg.deviceId !== id) return;
      confirm(d);
      return onEvent(d, msg);
    }
  }

  function confirm(d) {
    if (d.takeover) {
      // The receiver connected with the login of the new owner: it is theirs now.
      const t = d.takeover;
      delete d.takeover;
      d.keyHash = t.keyHash;
      d.name = t.name;
      d.phones = t.phones;
      d.offlineAlerted = false;
      openCalls.delete(d.deviceId);
      d.state = "linked";
      delete d.pendingAt;
      store.save();
      log(`takeover confirmed: ${d.deviceId}`);
      sendToPhones(d, { kind: "linked", title: "Cloud alerts on", body: d.name || d.deviceId }, 300);
      return;
    }
    if (d.state === "linked") return;
    d.state = "linked";
    delete d.pendingAt;
    store.save();
    log(`link confirmed: ${d.deviceId}`);
    sendToPhones(d, { kind: "linked", title: "Cloud alerts on", body: d.name || d.deviceId }, 300);
  }

  function onStatus(d, value, retained) {
    const was = d.status;
    d.status = value;
    d.statusAt = now();
    store.save();
    if (value === "online") {
      if (!retained) confirm(d);
      clearTimeout(offlineTimers.get(d.deviceId));
      offlineTimers.delete(d.deviceId);
      if (d.offlineAlerted) {
        d.offlineAlerted = false;
        sendToPhones(d, { kind: "online", title: "Receiver back online", body: d.name || d.deviceId }, 3600);
      }
      return;
    }
    if (value === "offline" && was !== "offline" && d.state === "linked" && !offlineTimers.has(d.deviceId)) {
      offlineTimers.set(d.deviceId, setTimeout(() => {
        offlineTimers.delete(d.deviceId);
        if (d.status !== "offline" || store.devices[d.deviceId] !== d) return;
        d.offlineAlerted = true;
        store.save();
        sendToPhones(d, {
          kind: "offline",
          title: "Receiver offline",
          body: `${d.name || d.deviceId}: no internet or no power. Calls still ring the local siren.`,
        }, 3600);
      }, OFFLINE_ALERT_MS));
    }
  }

  function onEvent(d, msg) {
    const p = msg.payload || {};
    const calls = openCalls.get(d.deviceId) || new Map();
    openCalls.set(d.deviceId, calls);
    const type = msg.eventType;
    if (type === "call_activated" || type === "call_repeated" || type === "call_overdue") {
      const what = BUTTON[p.buttonType] || "Call";
      const where = p.bedId || p.remoteName || (p.remoteSlot ? `Button ${p.remoteSlot}` : "");
      const call = {
        callId: clip(p.callId, 23),
        what,
        where,
        buttonType: p.buttonType || 0,
        at: p.callAt || p.at || Math.floor(now() / 1000),
        repeat: p.repeatCount || 0,
      };
      if (!call.callId) return;
      const isNew = !calls.has(call.callId);
      calls.set(call.callId, call);
      const push = (event, title) => sendToPhones(d, {
        kind: "call",
        event,
        callId: call.callId,
        title,
        body: [where, d.name].filter(Boolean).join(" · "),
        buttonType: String(call.buttonType),
        at: String(call.at),
        repeat: String(call.repeat),
      }, 600);
      push(type, type === "call_overdue" ? `${what} still waiting` : what);
      if (isNew) {
        const key = `${d.deviceId}/${call.callId}`;
        clearInterval(reminders.get(key));
        let count = 0;
        reminders.set(key, setInterval(() => {
          count += 1;
          if (!calls.has(call.callId) || store.devices[d.deviceId] !== d || count > MAX_REMINDERS) {
            clearInterval(reminders.get(key));
            reminders.delete(key);
            return;
          }
          push("call_reminder", `${what} still waiting`);
        }, REMINDER_MS));
        reminders.get(key).unref?.(); // never keeps the process alive on its own
      }
      return;
    }
    if (type === "call_attended" || type === "call_cleared") {
      const callId = clip(p.callId, 23);
      if (!callId) return;
      calls.delete(callId);
      clearInterval(reminders.get(`${d.deviceId}/${callId}`));
      reminders.delete(`${d.deviceId}/${callId}`);
      sendToPhones(d, {
        kind: "cleared",
        callId,
        by: clip(p.attendedBy, 23),
        method: clip(p.attendMethod, 12),
      }, 600);
    }
  }

  return {
    HttpError,
    api: { link, invite, join, updatePhone, removePhone, unlink, status, attend, test },
    onMessage,
    expirePending,
    stop() {
      for (const t of offlineTimers.values()) clearTimeout(t);
      for (const t of reminders.values()) clearInterval(t);
    },
  };
}

module.exports = { createBridge, HttpError };
