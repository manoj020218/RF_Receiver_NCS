"use strict";
// Per-receiver broker logins. Each receiver gets its own user name (= its device id) and a random
// password; the broker ACL pattern `jenixone/v1/+/+/+/%u/#` limits it to its own topics.
// Uses the official mosquitto_passwd tool, then reloads the broker (SIGHUP re-reads passwd + acl).

const { execFile } = require("node:child_process");
const { promisify } = require("node:util");

const run = promisify(execFile);

function createMosquitto({ passwdFile, mode, log }) {
  let chain = Promise.resolve(); // one change at a time: the passwd file is shared with other products

  const serial = (fn) => {
    const next = chain.then(fn, fn);
    chain = next.catch(() => undefined);
    return next;
  };

  const reload = async () => {
    await run("systemctl", ["reload", "mosquitto"]);
  };

  if (mode === "off") {
    return {
      setUser: async (user) => log(`mosquitto (off): set ${user}`),
      removeUser: async (user) => log(`mosquitto (off): remove ${user}`),
    };
  }

  return {
    setUser: (user, password) =>
      serial(async () => {
        await run("mosquitto_passwd", ["-b", passwdFile, user, password]);
        await reload();
      }),
    removeUser: (user) =>
      serial(async () => {
        try {
          await run("mosquitto_passwd", ["-D", passwdFile, user]);
        } catch (e) {
          log(`mosquitto: remove ${user}: ${e.message}`);
        }
        await reload();
      }),
  };
}

module.exports = { createMosquitto };
