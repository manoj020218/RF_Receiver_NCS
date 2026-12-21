import { useCallback, useEffect, useState } from "react";
import { FiBell, FiCloud, FiCloudOff, FiPower, FiUserPlus } from "react-icons/fi";

import { ApiError } from "./api";
import { cloud, cloudErrorText, cloudHome, cloudSupported, linkReceiver, unlinkReceiver, type CloudHome, type CloudStatus, type LinkStep } from "./cloud";
import type { SavedReceiver } from "./saved";
import type { Live } from "./useReceiver";

const STEP_TEXT: Record<LinkStep, string> = {
  token: "Getting this phone ready for alarms…",
  link: "Registering the receiver…",
  receiver: "Giving the receiver its cloud login…",
  waiting: "Waiting for the receiver to come online (up to a minute)…",
};

/** Settings › Alerts away from home: link this receiver to the cloud (home care), invite family phones. */
export function CloudSection({ live, receiver }: { live: Live; receiver: SavedReceiver }) {
  const [home, setHome] = useState<CloudHome | null>(() => cloudHome(receiver.deviceId));
  const [status, setStatus] = useState<CloudStatus | null>(null);
  const [step, setStep] = useState<LinkStep | null>(null);
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState<{ ok: boolean; text: string } | null>(null);
  const [code, setCode] = useState<string | null>(null);
  const [confirmOff, setConfirmOff] = useState(false);
  const [needsUpdate, setNeedsUpdate] = useState(false);

  const refresh = useCallback(async () => {
    if (!home) return;
    setStatus(await cloud.status(home).catch(() => null));
  }, [home]);

  useEffect(() => {
    void refresh();
    // Older firmware has no cloud alerts: say so before the user tries.
    void live.api.cloud().catch((e: unknown) => setNeedsUpdate(e instanceof ApiError && e.status === 404));
  }, [refresh, live.api]);

  async function run(action: () => Promise<string>) {
    setBusy(true);
    setMessage(null);
    try {
      setMessage({ ok: true, text: await action() });
    } catch (e) {
      setMessage({ ok: false, text: cloudErrorText(e) });
    } finally {
      setBusy(false);
      setStep(null);
    }
  }

  if (!cloudSupported()) return null;

  return (
    <>
      <div className="sb-sec">
        <h3>Alerts away from home</h3>
      </div>
      <div className="sb-card nc-pad">
        {!home ? (
          <>
            <div className="nc-hint" style={{ marginBottom: 10 }}>
              For home care: SOS and bathroom buttons also ring family phones anywhere, over the internet. Free. Needs internet on the
              home Wi-Fi; the local siren works without it.
            </div>
            {needsUpdate ? (
              <div className="nc-error">Update the receiver first (Receiver firmware, below): this needs version 0.4.0 or newer.</div>
            ) : (
              <button
                className="sb-btn primary"
                disabled={busy}
                onClick={() =>
                  void run(async () => {
                    const linked = await linkReceiver(live.api, receiver.deviceId, receiver.name, setStep);
                    setHome(linked);
                    setStatus(await cloud.status(linked).catch(() => null));
                    return "Alerts away from home are on. Tap “Send test alert” to check this phone.";
                  })
                }
                type="button"
              >
                <FiCloud size={15} /> {busy ? "Turning on…" : "Turn on alerts away from home"}
              </button>
            )}
            {step ? <div className="nc-hint" style={{ marginTop: 8 }}>{STEP_TEXT[step]}</div> : null}
          </>
        ) : (
          <>
            <div className="sb-row" style={{ padding: 0, marginBottom: 10 }}>
              <div className="swatch">{status?.online === false ? <FiCloudOff size={16} /> : <FiCloud size={16} />}</div>
              <div className="body">
                <div className="t">{status ? (status.online ? "On · receiver online" : "On · receiver offline") : "On"}</div>
                <div className="s">
                  {status ? `${status.phones.length} phone${status.phones.length === 1 ? "" : "s"} get alerts: ${status.phones.map((p) => p.name).join(", ")}` : "Checking…"}
                </div>
              </div>
            </div>
            <button
              className="sb-btn ghost"
              disabled={busy}
              onClick={() =>
                void run(async () => {
                  const r = await cloud.test(home);
                  return `Test alert sent to ${r.phones} phone${r.phones === 1 ? "" : "s"}. It should ring in a few seconds, even with the app closed.`;
                })
              }
              type="button"
            >
              <FiBell size={14} /> Send test alert
            </button>
            <button
              className="sb-btn ghost"
              disabled={busy}
              onClick={() =>
                void run(async () => {
                  const r = await cloud.invite(home);
                  setCode(r.code);
                  return "On the other phone: install Jenix SmartCall › Add a receiver › Join with a code.";
                })
              }
              style={{ marginTop: 8 }}
              type="button"
            >
              <FiUserPlus size={14} /> Add another phone
            </button>
            {code ? (
              <div className="nc-code" style={{ fontSize: 26, fontWeight: 700, letterSpacing: 3, textAlign: "center", margin: "12px 0 2px" }}>
                {code.slice(0, 4)} {code.slice(4)}
                <div className="nc-hint" style={{ fontSize: 12, fontWeight: 400, letterSpacing: 0 }}>Works once, for 15 minutes</div>
              </div>
            ) : null}
            {confirmOff ? (
              <button
                className="sb-btn danger"
                disabled={busy}
                onClick={() =>
                  void run(async () => {
                    await unlinkReceiver(live.api, home);
                    setHome(null);
                    setStatus(null);
                    setConfirmOff(false);
                    return "Alerts away from home are off for every phone.";
                  })
                }
                style={{ marginTop: 8 }}
                type="button"
              >
                <FiPower size={14} /> Yes, turn off for every phone
              </button>
            ) : (
              <button className="sb-btn ghost" disabled={busy} onClick={() => setConfirmOff(true)} style={{ marginTop: 8 }} type="button">
                <FiPower size={14} /> Turn off
              </button>
            )}
          </>
        )}
        {message ? <div className={message.ok ? "nc-ok" : "nc-error"}>{message.text}</div> : null}
      </div>
    </>
  );
}
