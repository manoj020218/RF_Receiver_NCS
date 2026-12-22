import { useState } from "react";
import { FiArrowLeft, FiBluetooth, FiCheckCircle, FiKey, FiLock, FiRadio, FiSearch, FiWifi } from "react-icons/fi";

import { BleSetupSheet, bleSupported } from "./BleSetup";
import { Sheet } from "./Sheet";

import { prepareNotifications, unlockAlarmSound } from "./alarm";
import { ApiError, HOTSPOT_HOST, receiverApi, setPendingKey, type Device } from "./api";
import { findReceivers, type Found } from "./discover";
import { accessKeyFromPin } from "./sha256";
import { cloudErrorText, cloudSupported, joinWithCode, type CloudHome } from "./cloud";
import type { SavedReceiver } from "./saved";

export function AddReceiverScreen({
  onAdded,
  onJoined,
  onBack
}: {
  onAdded: (r: SavedReceiver) => void;
  onJoined: (home: CloudHome) => void;
  onBack?: () => void;
}) {
  const [code, setCode] = useState("");
  const [joinError, setJoinError] = useState("");
  const [joining, setJoining] = useState(false);
  const cleanCode = code.replace(/[^A-Z0-9]/g, "");
  const [address, setAddress] = useState("");
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [bleOpen, setBleOpen] = useState(false);
  const [found, setFound] = useState<Found[] | null>(null);
  const [searching, setSearching] = useState(0); // 0 = idle, else progress 0..1 (+ tiny so it is truthy)
  const [pinFor, setPinFor] = useState<{ host: string; device: Device } | null>(null);
  const [pin, setPin] = useState("");
  const [pinError, setPinError] = useState("");

  const nameOf = (device: Device) => `SmartCall ${device.deviceId.slice(-4)}`;

  async function finish(host: string, device: Device, accessKey?: string) {
    const status = await receiverApi(host).status().catch(() => null);
    onAdded({ deviceId: device.deviceId, name: nameOf(device), host, lanIp: status?.stationIp, accessKey });
  }

  async function search() {
    unlockAlarmSound();
    prepareNotifications();
    setError("");
    setFound(null);
    setSearching(0.001);
    try {
      const list = await findReceivers((f) => setSearching(Math.max(0.001, f)));
      setFound(list);
      if (!list.length) setError("No receiver found on this Wi-Fi. Is the phone on the same Wi-Fi as the receiver?");
    } finally {
      setSearching(0);
    }
  }

  async function submitPin() {
    if (!pinFor) return;
    const key = accessKeyFromPin(pinFor.device.deviceId, pin);
    setBusy(true);
    setPinError("");
    setPendingKey(pinFor.host, key);
    try {
      await receiverApi(pinFor.host).status();
      await finish(pinFor.host, pinFor.device, key);
    } catch (e) {
      setPinError(e instanceof ApiError && e.status === 401 ? "Wrong PIN. Ask the person who set up the receiver." : "The receiver did not answer. Try again.");
    } finally {
      setPendingKey(pinFor.host, undefined);
      setBusy(false);
    }
  }

  async function connect(host: string, known?: Device) {
    unlockAlarmSound();
    prepareNotifications();
    setBusy(true);
    setError("");
    try {
      const device = known ?? (await receiverApi(host).probe());
      if (device.pinRequired) {
        setPin("");
        setPinError("");
        setPinFor({ host, device });
        return;
      }
      await finish(host, device);
    } catch {
      setError(
        host === HOTSPOT_HOST
          ? "No receiver found. Connect this phone to the receiver's Wi-Fi first (name starts with JNX), then try again."
          : `Nothing answered at ${host}. Check the address and that the phone is on the same Wi-Fi.`
      );
    } finally {
      setBusy(false);
    }
  }

  const typed = address.trim().replace(/^https?:\/\//, "").replace(/\/.*$/, "");

  return (
    <div className="sb-page">
      {onBack ? (
        <div className="sb-back">
          <button className="sb-iconbtn" onClick={onBack} type="button">
            <FiArrowLeft size={15} />
          </button>
          <h2>Add a receiver</h2>
        </div>
      ) : (
        <div className="sb-head">
          <div className="hi">
            <h1>Jenix SmartCall</h1>
            <p className="sc-tagline">One touch for Nurse, Waiter, Peon</p>
          </div>
        </div>
      )}

      <div className="sb-card">
        <div className="sb-row">
          <div className="swatch">1</div>
          <div className="body">
            <div className="t">Power on the receiver</div>
            <div className="s">Its LED blinks while it waits for setup.</div>
          </div>
        </div>
        <div className="sb-row">
          <div className="swatch">2</div>
          <div className="body">
            <div className="t">Join its Wi-Fi</div>
            <div className="s">In phone Settings › Wi-Fi pick the network starting with JNX. Stay connected if the phone says "no internet".</div>
          </div>
        </div>
        <div className="sb-row">
          <div className="swatch">3</div>
          <div className="body">
            <div className="t">Tap Connect</div>
            <div className="s">The phone also sets the receiver's clock.</div>
          </div>
        </div>
      </div>

      <button className="sb-btn primary" disabled={busy} onClick={() => void connect(HOTSPOT_HOST)} type="button">
        <FiRadio size={15} /> {busy ? "Looking for the receiver…" : "Connect to receiver"}
      </button>

      {bleSupported() ? (
        <>
          <div className="sb-sec" style={{ marginTop: 22 }}>
            <h3>Or set up with Bluetooth</h3>
          </div>
          <div className="nc-hint" style={{ marginBottom: 10 }}>
            Stand near the receiver. The phone finds it, gives it your Wi-Fi, and adds it, without leaving your Wi-Fi.
          </div>
          <button className="sb-btn ghost" disabled={busy} onClick={() => setBleOpen(true)} type="button">
            <FiBluetooth size={14} /> Set up with Bluetooth
          </button>
        </>
      ) : null}

      <div className="sb-sec" style={{ marginTop: 22 }}>
        <h3>Already on the building Wi-Fi?</h3>
      </div>
      <div className="nc-hint" style={{ marginBottom: 10 }}>
        Another nurse already set it up? Stay on the same Wi-Fi and search: no address to type.
      </div>
      <button className="sb-btn primary" disabled={busy || searching > 0} onClick={() => void search()} type="button">
        <FiSearch size={15} /> {searching > 0 ? `Searching… ${Math.round(searching * 100)}%` : "Find receivers on this Wi-Fi"}
      </button>
      {found && found.length ? (
        <div className="sb-card" style={{ marginTop: 10 }}>
          {found.map((f) => (
            <button className="sb-row nc-found" disabled={busy} key={f.device.deviceId} onClick={() => void connect(f.host, f.device)} type="button">
              <div className="swatch">{f.device.pinRequired ? <FiLock size={15} /> : <FiWifi size={15} />}</div>
              <div className="body">
                <div className="t">{nameOf(f.device)}</div>
                <div className="s">
                  {f.host} · firmware {f.device.firmwareVersion}
                  {f.device.pinRequired ? " · PIN needed" : ""}
                </div>
              </div>
            </button>
          ))}
        </div>
      ) : null}
      <div className="nc-hint" style={{ margin: "14px 0 8px" }}>Or type its address (Settings › Receiver on a phone that has it):</div>
      <div className="sb-field">
        <label>
          <FiWifi size={12} /> Receiver address
        </label>
        <input
          inputMode="decimal"
          onChange={(e) => setAddress(e.target.value)}
          placeholder="e.g. 192.168.1.50"
          type="text"
          value={address}
        />
      </div>
      <button className="sb-btn ghost" disabled={busy || !typed} onClick={() => void connect(typed)} type="button">
        <FiCheckCircle size={14} /> Connect by address
      </button>

      {error ? <div className="nc-error">{error}</div> : null}

      {pinFor ? (
        <Sheet onClose={() => setPinFor(null)} subtitle={`${nameOf(pinFor.device)} · ${pinFor.host}`} title="Enter the receiver PIN">
          <div className="nc-hint" style={{ marginBottom: 10 }}>
            This receiver is protected. Ask the person who set it up for the PIN. This phone remembers it.
          </div>
          <div className="sb-field">
            <input
              autoFocus
              inputMode="numeric"
              maxLength={12}
              onChange={(e) => setPin(e.target.value.replace(/\s/g, ""))}
              onKeyDown={(e) => e.key === "Enter" && pin.length >= 4 && void submitPin()}
              placeholder="PIN"
              type="password"
              value={pin}
            />
          </div>
          <button className="sb-btn primary" disabled={busy || pin.length < 4} onClick={() => void submitPin()} type="button">
            <FiLock size={14} /> {busy ? "Checking…" : "Add receiver"}
          </button>
          {pinError ? <div className="nc-error">{pinError}</div> : null}
        </Sheet>
      ) : null}

      {cloudSupported() ? (
        <>
          <div className="sb-sec" style={{ marginTop: 22 }}>
            <h3>Family phone away from home?</h3>
          </div>
          <div className="nc-hint" style={{ marginBottom: 10 }}>
            Join with the code from a phone that set up alerts away from home (Settings › Alerts away from home › Add another phone).
          </div>
          <div className="sb-field">
            <label>
              <FiKey size={12} /> Code
            </label>
            <input
              autoCapitalize="characters"
              maxLength={9}
              onChange={(e) => setCode(e.target.value.toUpperCase())}
              placeholder="ABCD 2345"
              type="text"
              value={code}
            />
          </div>
          <button
            className="sb-btn ghost"
            disabled={joining || cleanCode.length < 8}
            onClick={() => {
              setJoining(true);
              setJoinError("");
              joinWithCode(cleanCode)
                .then(onJoined)
                .catch((e: unknown) => setJoinError(cloudErrorText(e)))
                .finally(() => setJoining(false));
            }}
            type="button"
          >
            <FiKey size={14} /> {joining ? "Joining…" : "Join with a code"}
          </button>
          {joinError ? <div className="nc-error">{joinError}</div> : null}
        </>
      ) : null}

      {bleOpen ? (
        <BleSetupSheet
          onClose={() => setBleOpen(false)}
          onReady={(host) => {
            setBleOpen(false);
            void connect(host);
          }}
        />
      ) : null}
    </div>
  );
}
