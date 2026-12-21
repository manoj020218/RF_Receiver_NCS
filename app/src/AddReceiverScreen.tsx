import { useState } from "react";
import { FiArrowLeft, FiBluetooth, FiCheckCircle, FiKey, FiRadio, FiWifi } from "react-icons/fi";

import { BleSetupSheet, bleSupported } from "./BleSetup";

import { prepareNotifications, unlockAlarmSound } from "./alarm";
import { HOTSPOT_HOST, receiverApi } from "./api";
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

  async function connect(host: string) {
    unlockAlarmSound();
    prepareNotifications();
    setBusy(true);
    setError("");
    try {
      const device = await receiverApi(host).probe();
      const status = await receiverApi(host).status().catch(() => null);
      onAdded({
        deviceId: device.deviceId,
        name: device.productName && device.productName !== "" ? `SmartCall ${device.deviceId.slice(-4)}` : device.deviceId,
        host,
        lanIp: status?.stationIp
      });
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
