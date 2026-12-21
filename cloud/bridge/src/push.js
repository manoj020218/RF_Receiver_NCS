"use strict";
// Firebase Cloud Messaging. Data-only, high-priority messages: the app's own messaging service
// rings the alarm itself, also when the app was fully closed (same approach as Guard Patrol).
// Without a service account file the bridge still runs and only logs what it would send.

const fs = require("node:fs");

const DEAD_TOKEN = new Set([
  "messaging/registration-token-not-registered",
  "messaging/invalid-registration-token",
  "messaging/invalid-argument",
]);

function createPush(serviceAccountFile, log) {
  if (!serviceAccountFile || !fs.existsSync(serviceAccountFile)) {
    log("push: no Firebase service account, alerts are logged only");
    return {
      enabled: false,
      async send(tokens, data) {
        log(`push (disabled) to ${tokens.length}: ${JSON.stringify(data)}`);
        return { dead: [] };
      },
    };
  }
  const admin = require("firebase-admin");
  const app = admin.initializeApp({
    credential: admin.credential.cert(JSON.parse(fs.readFileSync(serviceAccountFile, "utf8"))),
  });
  const messaging = admin.messaging(app);
  return {
    enabled: true,
    /** tokens: string[]; data: flat object of strings; ttlSec: how long FCM keeps trying. */
    async send(tokens, data, ttlSec = 600) {
      if (!tokens.length) return { dead: [] };
      const strData = Object.fromEntries(Object.entries(data).map(([k, v]) => [k, String(v ?? "")]));
      const res = await messaging.sendEachForMulticast({
        tokens,
        data: strData,
        android: { priority: "high", ttl: ttlSec * 1000 },
      });
      const dead = [];
      res.responses.forEach((r, i) => {
        if (!r.success && DEAD_TOKEN.has(r.error?.code)) dead.push(tokens[i]);
        else if (!r.success) log(`push: ${r.error?.code || r.error?.message}`);
      });
      return { dead };
    },
  };
}

module.exports = { createPush };
