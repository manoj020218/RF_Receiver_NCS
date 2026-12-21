import { useEffect, useState } from "react";
import { FiAlertTriangle, FiCpu, FiDownload, FiRefreshCw, FiRotateCcw } from "react-icons/fi";

import type { Device } from "./api";
import type { Live } from "./useReceiver";

/** Receiver firmware shipped inside the app (public/firmware, firmware/build-for-app.sh). */
type Bundled = { family: string; version: string; file: string; size: number; sha256: string };

async function bundledFirmware(): Promise<Bundled | null> {
  try {
    const r = await fetch("./firmware/manifest.json", { cache: "no-store" });
    if (!r.ok) return null;
    const m = (await r.json()) as Bundled;
    return m.family === "smartcall-receiver" ? m : null;
  } catch {
    return null;
  }
}

function versionParts(v: string | undefined): number[] | null {
  const m = v?.match(/(\d+)\.(\d+)\.(\d+)/);
  return m ? m.slice(1).map(Number) : null;
}

/** >0 when a is newer than b; null when either is unknown. */
export function compareVersions(a: string | undefined, b: string | undefined): number | null {
  const x = versionParts(a);
  const y = versionParts(b);
  if (!x || !y) return null;
  for (let i = 0; i < 3; i += 1) if (x[i] !== y[i]) return x[i]! - y[i]!;
  return 0;
}

type Step = { kind: "idle" } | { kind: "uploading"; pct: number } | { kind: "restarting" } | { kind: "done"; text: string } | { kind: "error"; text: string };

export function MaintenanceSection({ live }: { live: Live }) {
  const [device, setDevice] = useState<Device | null>(null);
  const [bundled, setBundled] = useState<Bundled | null>(null);
  const [step, setStep] = useState<Step>({ kind: "idle" });
  const [confirm, setConfirm] = useState<"" | "restart" | "reset">("");

  useEffect(() => {
    void bundledFirmware().then(setBundled);
  }, []);
  useEffect(() => {
    if (live.link === "online" && step.kind !== "uploading") void live.api.device().then(setDevice).catch(() => undefined);
  }, [live.link, live.api, step.kind]);

  const newer = bundled && device ? (compareVersions(bundled.version, device.firmwareVersion) ?? 0) > 0 : false;
  const busy = step.kind === "uploading" || step.kind === "restarting";

  async function waitBack(expectVersion?: string) {
    setStep({ kind: "restarting" });
    const until = Date.now() + 60000;
    await new Promise((r) => setTimeout(r, 6000));
    while (Date.now() < until) {
      try {
        const d = await live.api.device();
        setDevice(d);
        setStep({
          kind: "done",
          text: expectVersion && d.firmwareVersion !== expectVersion ? `Receiver is back on ${d.firmwareVersion}.` : `Receiver is back${expectVersion ? ` on ${d.firmwareVersion}` : ""}.`
        });
        return;
      } catch {
        await new Promise((r) => setTimeout(r, 2000));
      }
    }
    setStep({ kind: "error", text: "The receiver has not answered yet. Check the phone is on the receiver's Wi-Fi." });
  }

  async function update() {
    if (!bundled) return;
    try {
      const file = await (await fetch(`./firmware/${bundled.file}`)).blob();
      if (file.size !== bundled.size) throw new Error("The firmware inside the app is damaged. Reinstall the app.");
      setStep({ kind: "uploading", pct: 0 });
      let sent = 0;
      try {
        await live.api.uploadFirmware(file, (f) => {
          sent = f;
          setStep({ kind: "uploading", pct: Math.round(f * 100) });
        });
      } catch (e) {
        // The receiver often restarts into the new firmware before its answer arrives, so a lost
        // connection after the whole file was sent is not a failure: check the version it comes back on.
        if (sent < 0.99) throw e;
      }
      await waitBack(bundled.version);
    } catch (e) {
      setStep({ kind: "error", text: e instanceof Error ? e.message : "Update failed" });
    }
  }

  async function act(kind: "restart" | "reset") {
    setConfirm("");
    try {
      if (kind === "restart") await live.api.restart();
      else await live.api.factoryReset();
    } catch {
      // The receiver may restart before the reply arrives.
    }
    await waitBack();
    if (kind === "reset") setStep({ kind: "done", text: "Factory reset done. Learn the buttons again and set the Wi-Fi." });
  }

  return (
    <>
      <div className="sb-sec">
        <h3>Receiver firmware</h3>
      </div>
      <div className="sb-card nc-pad">
        <div className="nc-toggle">
          <span>
            <FiCpu size={13} style={{ verticalAlign: -2, marginRight: 6 }} />
            Version on the receiver
          </span>
          <b>{device?.firmwareVersion ?? "—"}</b>
        </div>
        {bundled ? (
          <div className="nc-hint" style={{ marginBottom: 10 }}>
            {newer
              ? `Version ${bundled.version} is inside this app. Updating takes about a minute; calls pause while the receiver restarts.`
              : `Up to date (this app carries ${bundled.version}).`}
          </div>
        ) : null}
        {step.kind === "uploading" ? (
          <div className="sc-progress">
            <div style={{ width: `${step.pct}%` }} />
            <span>Sending… {step.pct}%</span>
          </div>
        ) : null}
        {step.kind === "restarting" ? <div className="nc-hint">Receiver is restarting…</div> : null}
        {step.kind === "done" ? <div className="nc-ok">{step.text}</div> : null}
        {step.kind === "error" ? <div className="nc-error">{step.text}</div> : null}
        {newer ? (
          <button className="sb-btn primary" disabled={busy || live.link !== "online"} onClick={() => void update()} type="button">
            <FiDownload size={15} /> Update receiver to {bundled?.version}
          </button>
        ) : null}
      </div>

      <div className="sb-sec">
        <h3>Maintenance</h3>
      </div>
      <div className="sb-card nc-pad">
        {confirm === "restart" ? (
          <button className="sb-btn danger" disabled={busy} onClick={() => void act("restart")} type="button">
            <FiRefreshCw size={14} /> Yes, restart now
          </button>
        ) : (
          <button className="sb-btn ghost" disabled={busy || live.link !== "online"} onClick={() => setConfirm("restart")} type="button">
            <FiRefreshCw size={14} /> Restart receiver
          </button>
        )}
        <div className="nc-hint" style={{ margin: "6px 0 14px" }}>
          Open calls stay open. The clock is set again by the internet or this phone.
        </div>
        {confirm === "reset" ? (
          <>
            <div className="nc-error">
              <FiAlertTriangle size={12} /> Forgets every button, call, history entry, setting and the Wi-Fi. Cannot be undone.
            </div>
            <button className="sb-btn danger" disabled={busy} onClick={() => void act("reset")} type="button">
              <FiRotateCcw size={14} /> Yes, erase everything
            </button>
            <button className="sb-btn ghost" onClick={() => setConfirm("")} type="button">
              Cancel
            </button>
          </>
        ) : (
          <button className="sb-btn ghost" disabled={busy || live.link !== "online"} onClick={() => setConfirm("reset")} type="button">
            <FiRotateCcw size={14} /> Factory reset
          </button>
        )}
      </div>
    </>
  );
}
