import { useEffect, useState } from "react";
import { FiLock, FiUnlock } from "react-icons/fi";

import { ApiError, receiverApi, setPendingKey } from "./api";
import { watchReceiver } from "./backgroundAlerts";
import { saveReceiver, type SavedReceiver } from "./saved";
import { accessKeyFromPin } from "./sha256";
import type { Live } from "./useReceiver";

function remember(receiver: SavedReceiver, host: string, accessKey: string | undefined): SavedReceiver {
  const next = { ...receiver, accessKey };
  saveReceiver(next);
  void watchReceiver(next, host);
  return next;
}

/** Settings: the installer sets, changes or removes the receiver PIN (firmware 0.5.0+). */
export function AccessPinSection({ live, receiver }: { live: Live; receiver: SavedReceiver }) {
  const [pinRequired, setPinRequired] = useState<boolean | null>(null);
  const [supported, setSupported] = useState(true);
  const [pin, setPin] = useState("");
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState<{ ok: boolean; text: string } | null>(null);

  useEffect(() => {
    void live.api
      .device()
      .then((d) => {
        setSupported(typeof d.pinRequired === "boolean");
        setPinRequired(Boolean(d.pinRequired));
      })
      .catch(() => undefined);
  }, [live.api]);

  async function apply(nextPin: string) {
    setBusy(true);
    setMessage(null);
    const key = nextPin ? accessKeyFromPin(receiver.deviceId, nextPin) : "";
    try {
      const r = await live.api.setAccessKey(key);
      remember(receiver, live.host, key || undefined);
      setPinRequired(r.pinRequired);
      setPin("");
      setMessage({
        ok: true,
        text: key ? "PIN saved. Other phones must enter it once; phones already added need it too." : "PIN removed. Any phone on this Wi-Fi can add the receiver."
      });
    } catch (e) {
      setMessage({ ok: false, text: e instanceof Error ? e.message : "Could not save the PIN." });
    } finally {
      setBusy(false);
    }
  }

  if (!supported) return null;
  return (
    <>
      <div className="sb-sec">
        <h3>Receiver PIN</h3>
      </div>
      <div className="sb-card nc-pad">
        <div className="nc-hint" style={{ marginBottom: 10 }}>
          {pinRequired
            ? "On. A phone needs this PIN once to add the receiver or change anything. Forgot it? Hold the receiver's reset button 10 s (erases its setup)."
            : "Off. Anyone on this Wi-Fi can find and add the receiver. Set a PIN (4-12 digits) so only your staff can."}
        </div>
        <div className="sb-field">
          <input
            inputMode="numeric"
            maxLength={12}
            onChange={(e) => setPin(e.target.value.replace(/\D/g, ""))}
            placeholder={pinRequired ? "New PIN" : "PIN"}
            type="password"
            value={pin}
          />
        </div>
        <div style={{ display: "flex", gap: 8, flexWrap: "wrap" }}>
          <button className="sb-btn primary" disabled={busy || pin.length < 4} onClick={() => void apply(pin)} type="button">
            <FiLock size={14} /> {pinRequired ? "Change PIN" : "Set PIN"}
          </button>
          {pinRequired ? (
            <button className="sb-btn" disabled={busy} onClick={() => void apply("")} type="button">
              <FiUnlock size={14} /> Remove PIN
            </button>
          ) : null}
        </div>
        {message ? <div className={message.ok ? "nc-ok" : "nc-error"}>{message.text}</div> : null}
      </div>
    </>
  );
}

/** Shown on a phone whose receiver got a PIN after it was added: enter it once. */
export function PinPrompt({ live, receiver, onSaved }: { live: Live; receiver: SavedReceiver; onSaved: (r: SavedReceiver) => void }) {
  const [pin, setPin] = useState("");
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");

  async function submit() {
    const key = accessKeyFromPin(receiver.deviceId, pin);
    setBusy(true);
    setError("");
    setPendingKey(live.host, key);
    try {
      await receiverApi(live.host).status();
      onSaved(remember(receiver, live.host, key));
      void live.refresh();
    } catch (e) {
      setError(e instanceof ApiError && e.status === 401 ? "Wrong PIN." : "The receiver did not answer. Try again.");
    } finally {
      setPendingKey(live.host, undefined);
      setBusy(false);
    }
  }

  return (
    <div className="sb-card nc-pad" style={{ margin: "12px 0" }}>
      <div className="t" style={{ fontWeight: 600, marginBottom: 4 }}>
        <FiLock size={14} /> This receiver now has a PIN
      </div>
      <div className="nc-hint" style={{ marginBottom: 10 }}>
        Calls are hidden until you enter it. Ask the person who set up the receiver.
      </div>
      <div className="sb-field">
        <input inputMode="numeric" maxLength={12} onChange={(e) => setPin(e.target.value.replace(/\D/g, ""))} placeholder="PIN" type="password" value={pin} />
      </div>
      <button className="sb-btn primary" disabled={busy || pin.length < 4} onClick={() => void submit()} type="button">
        {busy ? "Checking…" : "Unlock"}
      </button>
      {error ? <div className="nc-error">{error}</div> : null}
    </div>
  );
}
