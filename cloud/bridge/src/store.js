"use strict";
// Small JSON store (home care is free and small: hundreds of receivers, not millions).
// Written atomically (temp file + rename) and debounced.

const fs = require("node:fs");
const path = require("node:path");

class Store {
  constructor(file) {
    this.file = file;
    this.timer = null;
    this.data = { devices: {} };
    try {
      const parsed = JSON.parse(fs.readFileSync(file, "utf8"));
      this.data.devices = parsed.devices || {};
    } catch (e) {
      if (e.code !== "ENOENT") throw e;
      fs.mkdirSync(path.dirname(file), { recursive: true });
    }
  }

  get devices() { return this.data.devices; }

  save() {
    if (this.timer) return;
    this.timer = setTimeout(() => this.flush(), 200);
  }

  flush() {
    clearTimeout(this.timer);
    this.timer = null;
    const tmp = `${this.file}.tmp`;
    fs.writeFileSync(tmp, JSON.stringify(this.data, null, 1), { mode: 0o600 });
    fs.renameSync(tmp, this.file);
  }
}

module.exports = { Store };
