import { useCallback, useEffect, useState } from "react";
import { FiArrowLeft, FiBell, FiCheck, FiCloud, FiCloudOff, FiLogOut, FiRefreshCw } from "react-icons/fi";

import { cloud, cloudErrorText, leaveHome, type CloudHome, type CloudStatus } from "./cloud";

const ago = (epoch: number) => {
  const s = Math.max(0, Math.floor(Date.now() / 1000) - epoch);
  return s < 60 ? `${s} s ago` : s < 3600 ? `${Math.floor(s / 60)} min ago` : `${Math.floor(s / 3600)} h ago`;
};

/** A receiver followed over the internet only (joined with a code): open calls, attend, test. */
export function CloudHomeScreen({ home, onBack, onLeft }: { home: CloudHome; onBack: () => void; onLeft: () => void }) {
  const [status, setStatus] = useState<CloudStatus | null>(null);
  const [error, setError] = useState("");
  const [busy, setBusy] = useState("");
  const [note, setNote] = useState("");
  const [confirmLeave, setConfirmLeave] = useState(false);

  const refresh = useCallback(async () => {
    try {
      setStatus(await cloud.status(home));
      setError("");
    } catch (e) {
      setError(cloudErrorText(e));
    }
  }, [home]);

  useEffect(() => {
    void refresh();
    const t = window.setInterval(() => void refresh(), 5000);
    return () => window.clearInterval(t);
  }, [refresh]);

  async function act(id: string, action: () => Promise<string>) {
    setBusy(id);
    setNote("");
    try {
      setNote(await action());
      await refresh();
    } catch (e) {
      setError(cloudErrorText(e));
    } finally {
      setBusy("");
    }
  }

  const calls = status?.openCalls ?? [];

  return (
    <div className="sb-page">
      <div className="sb-back">
        <button className="sb-iconbtn" onClick={onBack} type="button">
          <FiArrowLeft size={15} />
        </button>
        <h2>{home.name}</h2>
      </div>

      <div className="sb-card">
        <div className="sb-row">
          <div className="swatch">{status?.online === false ? <FiCloudOff size={16} /> : <FiCloud size={16} />}</div>
          <div className="body">
            <div className="t">{!status ? "Checking…" : status.online ? "Receiver online" : "Receiver offline"}</div>
            <div className="s">
              {status && !status.online
                ? "No internet or no power at home. Calls still ring the local siren."
                : "Calls from home ring this phone, even with the app closed."}
            </div>
          </div>
          <div className="r">
            <button className="sb-iconbtn" onClick={() => void refresh()} type="button">
              <FiRefreshCw size={14} />
            </button>
          </div>
        </div>
      </div>

      <div className="sb-sec">
        <h3>{calls.length ? `Open calls (${calls.length})` : "No open calls"}</h3>
      </div>
      {calls.map((c) => (
        <div className="sb-card nc-pad" key={c.callId} style={{ borderLeft: "4px solid var(--danger, #eb5757)" }}>
          <div className="t" style={{ fontWeight: 700, fontSize: 18 }}>{c.what}</div>
          <div className="nc-hint">
            {[c.where, c.at ? ago(c.at) : "", c.repeat > 1 ? `pressed ${c.repeat}×` : ""].filter(Boolean).join(" · ")}
          </div>
          <button
            className="sb-btn primary"
            disabled={busy !== "" || !status?.online}
            onClick={() => void act(c.callId, async () => (await cloud.attend(home, c.callId), "Call marked attended. The siren at home stops."))}
            style={{ marginTop: 10 }}
            type="button"
          >
            <FiCheck size={15} /> {busy === c.callId ? "Attending…" : "Attend"}
          </button>
        </div>
      ))}

      <button
        className="sb-btn ghost"
        disabled={busy !== ""}
        onClick={() => void act("test", async () => (await cloud.test(home), "Test alert sent. This phone should ring in a few seconds."))}
        style={{ marginTop: 14 }}
        type="button"
      >
        <FiBell size={14} /> Send test alert
      </button>

      {note ? <div className="nc-ok">{note}</div> : null}
      {error ? <div className="nc-error">{error}</div> : null}

      <div className="sb-danger">
        <h4>Stop alerts on this phone</h4>
        <p>Other family phones keep getting alerts.</p>
        {confirmLeave ? (
          <button className="sb-btn danger" onClick={() => void leaveHome(home).then(onLeft)} type="button">
            <FiLogOut size={14} /> Yes, stop on this phone
          </button>
        ) : (
          <button className="sb-btn ghost" onClick={() => setConfirmLeave(true)} type="button">
            Stop alerts on this phone
          </button>
        )}
      </div>
    </div>
  );
}
