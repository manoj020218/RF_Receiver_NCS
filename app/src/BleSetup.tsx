import { BleClient, numbersToDataView, type ScanResult } from "@capacitor-community/bluetooth-le";
import { Capacitor } from "@capacitor/core";
import { useEffect, useRef, useState } from "react";
import { FiBluetooth, FiCheckCircle, FiEye, FiEyeOff, FiLock, FiRefreshCw, FiWifi } from "react-icons/fi";

import { receiverApi } from "./api";
import { Sheet } from "./Sheet";

/*
 * Wi-Fi setup over Bluetooth (receiver firmware BleProvisioningService):
 * service FF00, write FF01 = {"wifiSsid","wifiPassword"} or {"scan":true},
 * notify/read FF02 = {"status", "ip"?}, read FF03 = [[ssid, rssi, secured], …] (firmware 0.3.1+).
 * Firmware 0.3.0+ reports {"status":"connected","ip":"…"} once it is on the Wi-Fi.
 *
 * When the receiver moves from its own hotspot to the building Wi-Fi, the radio switches and the
 * Bluetooth link often drops, so the "connected" news can be lost. The phone then reconnects and
 * reads the status again instead of reporting a failure that did not happen.
 */
const uuid16 = (short: string) => `0000${short.toLowerCase()}-0000-1000-8000-00805f9b34fb`;
const SERVICE = uuid16("FF00");
const WRITE = uuid16("FF01");
const STATUS = uuid16("FF02");
const NETWORKS = uuid16("FF03");
const NAME_PREFIX = "JNX-RFNC";
const JOIN_WAIT_MS = 60000;
const LAST_SSID = "smartcall.lastWifi";
const OTHER = "__other__";

export const bleSupported = () => Capacitor.isNativePlatform();

type Network = { ssid: string; rssi: number; secured: boolean };
type Status = { status?: string; ip?: string; message?: string };

type Phase =
  | { kind: "scan" }
  | { kind: "pick" }
  | { kind: "wifi"; device: ScanResult; loading: boolean }
  | { kind: "joining"; device: ScanResult; note: string }
  | { kind: "error"; text: string };

const decode = (view: DataView) => new TextDecoder().decode(view.buffer.slice(view.byteOffset, view.byteOffset + view.byteLength));
const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));
const signal = (rssi: number) => (rssi > -60 ? "Strong" : rssi > -75 ? "Good" : "Weak");

function lastSsid() {
  try {
    return window.localStorage.getItem(LAST_SSID) ?? "";
  } catch {
    return "";
  }
}

export function BleSetupSheet({ onClose, onReady }: { onClose: () => void; onReady: (host: string) => void }) {
  const [phase, setPhase] = useState<Phase>({ kind: "scan" });
  const [found, setFound] = useState<ScanResult[]>([]);
  const [networks, setNetworks] = useState<Network[]>([]);
  const [typing, setTyping] = useState(false);
  const [ssid, setSsid] = useState(lastSsid);
  const [password, setPassword] = useState("");
  const [showPassword, setShowPassword] = useState(false);
  const connected = useRef<string | null>(null);
  const onStatus = useRef<(s: Status) => void>(() => undefined);

  async function scan() {
    setFound([]);
    setPhase({ kind: "scan" });
    try {
      await BleClient.initialize({ androidNeverForLocation: true });
      if (!(await BleClient.isEnabled())) {
        setPhase({ kind: "error", text: "Bluetooth is off. Turn it on and try again." });
        return;
      }
      const seen = new Map<string, ScanResult>();
      await BleClient.requestLEScan({ namePrefix: NAME_PREFIX }, (r) => {
        seen.set(r.device.deviceId, r);
        setFound([...seen.values()].sort((a, b) => (b.rssi ?? -127) - (a.rssi ?? -127)));
      });
      await sleep(6000);
      await BleClient.stopLEScan();
      setPhase(seen.size ? { kind: "pick" } : { kind: "error", text: "No receiver found nearby. Stand close to it (within a few metres) with the receiver powered on." });
    } catch (e) {
      setPhase({ kind: "error", text: e instanceof Error ? e.message : "Bluetooth is not available" });
    }
  }

  useEffect(() => {
    void scan();
    return () => {
      void BleClient.stopLEScan().catch(() => undefined);
      if (connected.current) void BleClient.disconnect(connected.current).catch(() => undefined);
    };
  }, []);

  /** Connects (again) and listens to the status characteristic. */
  async function link(id: string) {
    if (connected.current === id) return;
    await BleClient.connect(id, () => (connected.current = null));
    connected.current = id;
    await BleClient.startNotifications(id, SERVICE, STATUS, (value) => {
      try {
        onStatus.current(JSON.parse(decode(value)) as Status);
      } catch {
        // ignore a partial message
      }
    });
  }

  async function send(id: string, body: object) {
    await BleClient.write(id, SERVICE, WRITE, numbersToDataView([...new TextEncoder().encode(JSON.stringify(body))]));
  }

  async function readStatus(id: string): Promise<Status> {
    return JSON.parse(decode(await BleClient.read(id, SERVICE, STATUS))) as Status;
  }

  /** Picked a receiver: connect and ask it which Wi-Fi networks it can hear (older firmware: type the name). */
  async function choose(device: ScanResult) {
    const id = device.device.deviceId;
    setNetworks([]);
    setTyping(false);
    setPhase({ kind: "wifi", device, loading: true });
    try {
      await link(id);
      const done = new Promise<void>((resolve) => {
        onStatus.current = (s) => {
          if (s.status === "networks" || s.status === "invalid") resolve();
        };
        setTimeout(resolve, 10000);
      });
      await send(id, { scan: true });
      await done;
      onStatus.current = () => undefined;
      const text = decode(await BleClient.read(id, SERVICE, NETWORKS));
      const raw = JSON.parse(text) as [string, number, boolean][];
      const list = raw.map(([name, rssi, secured]) => ({ ssid: name, rssi, secured }));
      setNetworks(list);
      if (!list.length) setTyping(true);
      else if (!ssid || !list.some((n) => n.ssid === ssid)) setSsid(list[0]!.ssid);
    } catch {
      setTyping(true); // firmware before 0.3.1 has no network list
    }
    setPhase({ kind: "wifi", device, loading: false });
  }

  async function join(device: ScanResult) {
    const id = device.device.deviceId;
    const name = ssid.trim();
    setPhase({ kind: "joining", device, note: "Sending the Wi-Fi details…" });
    try {
      window.localStorage.setItem(LAST_SSID, name);
    } catch {
      // storage unavailable: nothing to remember
    }
    try {
      // Filled in by the notification callback or by our own status reads.
      const got: { ip: string | null; rejected: boolean } = { ip: null, rejected: false };
      onStatus.current = (s) => {
        if (s.status === "applied") setPhase({ kind: "joining", device, note: `Receiver is joining “${name}”…` });
        if (s.status === "invalid") got.rejected = true;
        if (s.status === "connected" && s.ip) got.ip = s.ip;
      };
      await link(id);
      await send(id, { wifiSsid: name, wifiPassword: password });

      // Wait for the "connected" news; if the link dropped, reconnect and read the status ourselves.
      const until = Date.now() + JOIN_WAIT_MS;
      while (!got.ip && !got.rejected && Date.now() < until) {
        await sleep(3000);
        if (got.ip || got.rejected) break;
        try {
          if (!connected.current) {
            setPhase({ kind: "joining", device, note: `Receiver is joining “${name}”… checking again` });
            await link(id);
          }
          const s = await readStatus(id);
          if (s.status === "connected" && s.ip) got.ip = s.ip;
        } catch {
          connected.current = null; // receiver busy switching Wi-Fi; try again shortly
        }
      }
      onStatus.current = () => undefined;
      if (connected.current) await BleClient.disconnect(connected.current).catch(() => undefined);
      connected.current = null;
      if (got.rejected) {
        setPhase({ kind: "error", text: "The receiver did not accept the Wi-Fi details." });
        return;
      }
      const host = got.ip;
      if (!host) {
        setPhase({ kind: "error", text: `The receiver could not join “${name}”. Check the Wi-Fi name and password (2.4 GHz networks only) and try again.` });
        return;
      }

      // The phone may still be switching networks (for example off the receiver's own hotspot).
      setPhase({ kind: "joining", device, note: `Receiver is on “${name}” at ${host}. Checking from this phone…` });
      const reachBy = Date.now() + 30000;
      for (;;) {
        try {
          await receiverApi(host).probe();
          break;
        } catch {
          if (Date.now() > reachBy) {
            setPhase({
              kind: "error",
              text: `The receiver joined “${name}” at ${host}, but this phone cannot reach it. Connect this phone to “${name}” and add it by address ${host}.`
            });
            return;
          }
          await sleep(3000);
        }
      }
      onReady(host);
    } catch (e) {
      onStatus.current = () => undefined;
      if (connected.current) await BleClient.disconnect(connected.current).catch(() => undefined);
      connected.current = null;
      setPhase({ kind: "error", text: e instanceof Error ? e.message : "Setup failed" });
    }
  }

  return (
    <Sheet onClose={onClose} subtitle="Give the receiver your Wi-Fi from here, without joining its own Wi-Fi" title="Set up with Bluetooth">
      {phase.kind === "scan" ? (
        <div className="nc-listen">
          <div className="nc-listen-ring">
            <FiBluetooth size={30} />
          </div>
          <b>Looking for receivers nearby…</b>
          <span>{found.length ? `${found.length} found` : "Stay close to the receiver"}</span>
        </div>
      ) : null}

      {phase.kind === "pick" ? (
        <>
          <div className="sb-card">
            {found.map((r) => (
              <button className="sb-row nc-rowbtn" key={r.device.deviceId} onClick={() => void choose(r)} type="button">
                <div className="swatch">
                  <FiBluetooth size={15} />
                </div>
                <div className="body">
                  <div className="t">{r.device.name ?? r.localName ?? "Receiver"}</div>
                  <div className="s">{(r.rssi ?? -100) > -70 ? "Very close" : (r.rssi ?? -100) > -85 ? "Nearby" : "Far"}</div>
                </div>
              </button>
            ))}
          </div>
          <button className="sb-btn ghost" onClick={() => void scan()} type="button">
            <FiRefreshCw size={14} /> Search again
          </button>
        </>
      ) : null}

      {phase.kind === "wifi" && phase.loading ? (
        <div className="nc-listen">
          <div className="nc-listen-ring">
            <FiWifi size={30} />
          </div>
          <b>Asking the receiver which Wi-Fi it can see…</b>
          <span>A few seconds</span>
        </div>
      ) : null}

      {phase.kind === "wifi" && !phase.loading ? (
        <>
          <div className="nc-hint" style={{ marginBottom: 10 }}>
            {phase.device.device.name}: pick the Wi-Fi that phones at the desk use (2.4 GHz).
          </div>
          {networks.length && !typing ? (
            <div className="sb-field">
              <label>
                <FiWifi size={12} /> Wi-Fi name
              </label>
              <select
                onChange={(e) => (e.target.value === OTHER ? (setTyping(true), setSsid("")) : setSsid(e.target.value))}
                value={ssid}
              >
                {networks.map((n) => (
                  <option key={n.ssid} value={n.ssid}>
                    {n.ssid} · {signal(n.rssi)}{n.secured ? "" : " · open"}
                  </option>
                ))}
                <option value={OTHER}>Other network…</option>
              </select>
              <button className="sb-btn ghost" onClick={() => void choose(phase.device)} style={{ marginTop: 6 }} type="button">
                <FiRefreshCw size={14} /> Scan again
              </button>
            </div>
          ) : (
            <div className="sb-field">
              <label>
                <FiWifi size={12} /> Wi-Fi name
              </label>
              <input autoCapitalize="off" autoCorrect="off" onChange={(e) => setSsid(e.target.value)} type="text" value={ssid} />
            </div>
          )}
          <div className="sb-field">
            <label>
              <FiLock size={12} /> Password
            </label>
            <div style={{ position: "relative" }}>
              <input
                autoCapitalize="off"
                autoCorrect="off"
                onChange={(e) => setPassword(e.target.value)}
                style={{ paddingRight: 52 }}
                type={showPassword ? "text" : "password"}
                value={password}
              />
              <button
                aria-label={showPassword ? "Hide password" : "Show password"}
                onClick={() => setShowPassword((v) => !v)}
                style={{ position: "absolute", right: 0, top: 0, width: 48, height: "100%", border: 0, background: "transparent", color: "var(--muted)", display: "grid", placeItems: "center" }}
                type="button"
              >
                {showPassword ? <FiEyeOff size={18} /> : <FiEye size={18} />}
              </button>
            </div>
          </div>
          <button className="sb-btn primary" disabled={!ssid.trim()} onClick={() => void join(phase.device)} type="button">
            <FiCheckCircle size={15} /> Connect receiver
          </button>
        </>
      ) : null}

      {phase.kind === "joining" ? (
        <div className="nc-listen">
          <div className="nc-listen-ring">
            <FiWifi size={30} />
          </div>
          <b>{phase.note}</b>
          <span>This can take up to a minute</span>
        </div>
      ) : null}

      {phase.kind === "error" ? (
        <>
          <div className="nc-error">{phase.text}</div>
          <button className="sb-btn ghost" onClick={() => void scan()} type="button">
            <FiRefreshCw size={14} /> Try again
          </button>
        </>
      ) : null}
    </Sheet>
  );
}
