import { BleClient, numbersToDataView, type ScanResult } from "@capacitor-community/bluetooth-le";
import { Capacitor } from "@capacitor/core";
import { useEffect, useRef, useState } from "react";
import { FiBluetooth, FiCheckCircle, FiLock, FiRefreshCw, FiWifi } from "react-icons/fi";

import { receiverApi } from "./api";
import { Sheet } from "./Sheet";

/*
 * Wi-Fi setup over Bluetooth (receiver firmware BleProvisioningService):
 * service FF00, write FF01 = {"wifiSsid","wifiPassword"}, notify FF02 = {"status", "ip"?}.
 * Firmware 0.3.0+ reports {"status":"connected","ip":"…"} once it is on the Wi-Fi.
 */
const uuid16 = (short: string) => `0000${short.toLowerCase()}-0000-1000-8000-00805f9b34fb`;
const SERVICE = uuid16("FF00");
const WRITE = uuid16("FF01");
const STATUS = uuid16("FF02");
const NAME_PREFIX = "JNX-RFNC";
const JOIN_WAIT_MS = 40000;

export const bleSupported = () => Capacitor.isNativePlatform();

type Phase =
  | { kind: "scan" }
  | { kind: "pick" }
  | { kind: "wifi"; device: ScanResult }
  | { kind: "joining"; device: ScanResult; note: string }
  | { kind: "error"; text: string };

const decode = (view: DataView) => new TextDecoder().decode(view.buffer.slice(view.byteOffset, view.byteOffset + view.byteLength));

export function BleSetupSheet({ onClose, onReady }: { onClose: () => void; onReady: (host: string) => void }) {
  const [phase, setPhase] = useState<Phase>({ kind: "scan" });
  const [found, setFound] = useState<ScanResult[]>([]);
  const [ssid, setSsid] = useState("");
  const [password, setPassword] = useState("");
  const connected = useRef<string | null>(null);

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
      await new Promise((r) => setTimeout(r, 6000));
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

  async function join(device: ScanResult) {
    setPhase({ kind: "joining", device, note: "Connecting to the receiver…" });
    const id = device.device.deviceId;
    try {
      await BleClient.connect(id, () => (connected.current = null));
      connected.current = id;
      const ip = await new Promise<string | null>((resolve, reject) => {
        // No "connected" news in time: read the status once (it may already be on that Wi-Fi).
        const timer = setTimeout(() => {
          void BleClient.read(id, SERVICE, STATUS)
            .then((v) => {
              const msg = JSON.parse(decode(v)) as { status?: string; ip?: string };
              resolve(msg.status === "connected" && msg.ip ? msg.ip : null);
            })
            .catch(() => resolve(null));
        }, JOIN_WAIT_MS);
        void BleClient.startNotifications(id, SERVICE, STATUS, (value) => {
          try {
            const msg = JSON.parse(decode(value)) as { status?: string; ip?: string };
            if (msg.status === "applied") setPhase({ kind: "joining", device, note: `Receiver is joining “${ssid}”…` });
            if (msg.status === "invalid") reject(new Error("The receiver did not accept the Wi-Fi details."));
            if (msg.status === "connected" && msg.ip) {
              clearTimeout(timer);
              resolve(msg.ip);
            }
          } catch {
            // ignore a partial message
          }
        })
          .then(() => {
            setPhase({ kind: "joining", device, note: "Sending the Wi-Fi details…" });
            const body = JSON.stringify({ wifiSsid: ssid.trim(), wifiPassword: password });
            return BleClient.write(id, SERVICE, WRITE, numbersToDataView([...new TextEncoder().encode(body)]));
          })
          .catch(reject);
      });
      await BleClient.disconnect(id).catch(() => undefined);
      connected.current = null;
      if (!ip) {
        setPhase({ kind: "error", text: `The receiver could not join “${ssid}”. Check the Wi-Fi name and password (2.4 GHz networks only) and try again.` });
        return;
      }
      setPhase({ kind: "joining", device, note: `Receiver is on the Wi-Fi at ${ip}. Checking from this phone…` });
      await receiverApi(ip).probe();
      onReady(ip);
    } catch (e) {
      if (connected.current) await BleClient.disconnect(connected.current).catch(() => undefined);
      connected.current = null;
      setPhase({
        kind: "error",
        text:
          e instanceof Error && /not reachable|no answer/i.test(e.message)
            ? "The receiver joined the Wi-Fi, but this phone cannot reach it. Connect this phone to the same Wi-Fi and add it by address."
            : e instanceof Error
              ? e.message
              : "Setup failed"
      });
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
              <button className="sb-row nc-rowbtn" key={r.device.deviceId} onClick={() => setPhase({ kind: "wifi", device: r })} type="button">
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

      {phase.kind === "wifi" ? (
        <>
          <div className="nc-hint" style={{ marginBottom: 10 }}>
            {phase.device.device.name}: the Wi-Fi that phones at the desk use (2.4 GHz).
          </div>
          <div className="sb-field">
            <label>
              <FiWifi size={12} /> Wi-Fi name
            </label>
            <input autoCapitalize="off" onChange={(e) => setSsid(e.target.value)} type="text" value={ssid} />
          </div>
          <div className="sb-field">
            <label>
              <FiLock size={12} /> Password
            </label>
            <input onChange={(e) => setPassword(e.target.value)} type="password" value={password} />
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
          <span>This can take half a minute</span>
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
