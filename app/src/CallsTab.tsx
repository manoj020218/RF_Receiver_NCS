import { useEffect, useState } from "react";
import { FiBell, FiBellOff, FiCheck, FiChevronRight, FiClock, FiInfo, FiMoon, FiRepeat, FiShield, FiUser, FiWifi, FiWifiOff } from "react-icons/fi";

import { alarmMutedUntil, muteAlarm, unlockAlarmSound, unmuteAlarm } from "./alarm";
import { sortCalls } from "./alerts";
import { offDutyUntil, refreshWatch, setDuty } from "./backgroundAlerts";
import { buttonTypeLabel, type Call } from "./api";
import { ago, bedLabel, clockTime } from "./format";
import { getMyWards, getNurseName, setMyWards, setNurseName, type SavedReceiver } from "./saved";
import { activeMode } from "./modes";
import { Sheet } from "./Sheet";
import type { Live } from "./useReceiver";

export function CallsTab({ live, receiver, wards, holdSeconds, onSwitch }: { live: Live; receiver: SavedReceiver; wards: string[]; holdSeconds: number; onSwitch: () => void }) {
  const [myWards, setMy] = useState<string[]>(() => getMyWards(receiver.deviceId));
  const [mutedUntil, setMutedUntil] = useState(alarmMutedUntil());
  const [attending, setAttending] = useState<Call | null>(null);
  const [nurse, setNurse] = useState(getNurseName());
  const [busy, setBusy] = useState(false);
  const [error, setError] = useState("");
  const [, tick] = useState(0);

  // Ages count up between polls; mute countdown clears itself.
  useEffect(() => {
    const t = setInterval(() => {
      tick((n) => n + 1);
      setMutedUntil(alarmMutedUntil());
    }, 1000);
    return () => clearInterval(t);
  }, []);

  const [offUntil, setOffUntil] = useState(offDutyUntil());
  const [dutySheet, setDutySheet] = useState(false);
  const goDuty = (hours: number) => {
    setDutySheet(false);
    void setDuty(hours).then(() => setOffUntil(offDutyUntil()));
  };
  const offDuty = offUntil !== 0;
  const timeOf = (ms: number) => new Date(ms).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit" });

  const tz = live.status?.time?.tzOffsetMinutes ?? 330;
  const visible = sortCalls(live.calls).filter((c) => myWards.length === 0 || !c.wardId || myWards.includes(c.wardId));
  const hiddenCount = live.calls.length - visible.length;
  const nowEpoch = live.status?.time?.epoch ?? 0;

  function toggleWard(ward: string) {
    const next = myWards.includes(ward) ? myWards.filter((w) => w !== ward) : [...myWards, ward];
    setMy(next);
    setMyWards(receiver.deviceId, next);
    refreshWatch();
  }

  async function attend(call: Call) {
    setBusy(true);
    setError("");
    try {
      setNurseName(nurse);
      refreshWatch();
      await live.api.attend(call.callId, nurse.trim());
      setAttending(null);
      await live.refresh();
    } catch (e) {
      setError(e instanceof Error ? e.message : "Could not mark attended");
    } finally {
      setBusy(false);
    }
  }

  return (
    <>
      <div className={`nc-hero ${visible.length && !offDuty ? "calling" : ""} ${offDuty ? "paused" : ""}`} onClick={unlockAlarmSound}>
        <div className="nc-hero-top">
          <button className="nc-link" onClick={onSwitch} type="button">
            {live.link === "online" ? <FiWifi size={13} /> : <FiWifiOff size={13} />}
            {receiver.name}
            <span className={`nc-dot ${live.link}`} />
          </button>
          <span className="nc-clock">{nowEpoch ? clockTime(nowEpoch, tz) : ""}</span>
        </div>
        <div className="nc-hero-count">{visible.length}</div>
        <div className="nc-hero-label">
          {live.link === "offline"
            ? "Receiver not reachable — check Wi-Fi"
            : visible.length === 0
              ? "No open calls"
              : visible.length === 1
                ? `Call waiting for a ${activeMode().staff}`
                : `Calls waiting for a ${activeMode().staff}`}
        </div>
        {live.status?.relayOn ? <div className="nc-pill">Siren / strobe ON</div> : null}
        {offDuty ? <div className="nc-pill"><FiBellOff size={11} /> Off duty · alarms paused on this phone</div> : null}
      </div>

      <button
        aria-checked={!offDuty}
        className={`nc-duty ${offDuty ? "off" : "on"}`}
        onClick={() => (offDuty ? goDuty(0) : setDutySheet(true))}
        role="switch"
        type="button"
      >
        <span className="nc-duty-icon">{offDuty ? <FiMoon size={20} /> : <FiShield size={20} />}</span>
        <span className="nc-duty-text">
          <b>{offDuty ? "Off duty" : "On duty"}</b>
          <small>
            {offDuty
              ? offUntil > 0
                ? `Alarms paused till ${timeOf(offUntil)} · tap to resume`
                : "Alarms paused · tap to resume"
              : "This phone rings for every call"}
          </small>
        </span>
        <span aria-hidden className={`sb-switch ${offDuty ? "" : "on"}`} />
      </button>
      {dutySheet ? (
        <Sheet onClose={() => setDutySheet(false)} subtitle="Pause alarms on this phone" title="Going off duty?">
          <div className="nc-duty-list">
            {[1, 4, 8, 12].map((h) => (
              <button className="nc-duty-opt" key={h} onClick={() => goDuty(h)} type="button">
                <FiClock size={18} />
                <span>
                  <b>{h === 1 ? "1 hour" : `${h} hours`}</b>
                  <small>Back on duty at {timeOf(Date.now() + h * 3600000)}</small>
                </span>
                <FiChevronRight size={18} />
              </button>
            ))}
            <button className="nc-duty-opt" onClick={() => goDuty(-1)} type="button">
              <FiMoon size={18} />
              <span>
                <b>Until I turn it back on</b>
                <small>For days off or leave</small>
              </span>
              <FiChevronRight size={18} />
            </button>
          </div>
          <div className="nc-duty-note">
            <FiInfo size={15} />
            <span>The siren and other staff phones keep working. Only this phone stays quiet.</span>
          </div>
        </Sheet>
      ) : null}

      <div className="nc-toolbar">
        {mutedUntil ? (
          <button className="sb-pickchip on" onClick={() => { unmuteAlarm(); setMutedUntil(0); }} type="button">
            <FiBellOff size={12} /> Muted till {new Date(mutedUntil).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit" })}
          </button>
        ) : (
          <button className="sb-pickchip" onClick={() => { muteAlarm(15); setMutedUntil(alarmMutedUntil()); }} type="button">
            <FiBell size={12} /> Mute phone alarm 15 min
          </button>
        )}
      </div>

      {wards.length > 1 ? (
        <>
          <div className="sb-sec">
            <h3>{activeMode().areas} on this phone</h3>
            <span className="nc-hint">{myWards.length ? `${myWards.length} selected` : `All ${activeMode().areas.toLowerCase()}`}</span>
          </div>
          <div className="sb-chiprow">
            {wards.map((w) => (
              <button className={`sb-pickchip ${myWards.includes(w) ? "on" : ""}`} key={w} onClick={() => toggleWard(w)} type="button">
                {w}
              </button>
            ))}
          </div>
        </>
      ) : null}

      {visible.length === 0 ? (
        <div className="sb-empty">
          {live.link === "online" ? `All quiet. A call appears here the moment a ${activeMode().caller} presses the button.` : "Waiting for the receiver…"}
          {hiddenCount ? <div style={{ marginTop: 8 }}>{hiddenCount} call(s) in other {activeMode().areas.toLowerCase()}.</div> : null}
        </div>
      ) : (
        <div className="nc-calls">
          {visible.map((call) => (
            <div className={`nc-call ${call.overdue ? "overdue" : ""}`} key={call.callId}>
              <div className="nc-call-bed">{call.bedId || "?"}</div>
              <div className="nc-call-body">
                <div className="t">{bedLabel(call.bedId, call.remoteName)}</div>
                <div className="s">
                  {buttonTypeLabel(call.buttonType)}
                  {call.wardId ? ` · ${call.wardId}` : ""}
                </div>
                <div className="s">
                  {call.createdAt ? `${clockTime(call.createdAt, tz)} · ` : ""}waiting {ago(call.firstPressedAgeMs)}
                  {call.pressCount > 1 ? (
                    <span className="nc-repeat">
                      <FiRepeat size={10} /> {call.pressCount}×
                    </span>
                  ) : null}
                  {call.overdue ? <span className="nc-late">LATE</span> : null}
                </div>
              </div>
              <button className="nc-attend" onClick={() => { setError(""); setAttending(call); }} type="button">
                <FiCheck size={16} /> Attend
              </button>
            </div>
          ))}
        </div>
      )}

      {holdSeconds > 0 ? (
        <div className="sb-info">
          At the {activeMode().place.toLowerCase()}, the {activeMode().staff} can also hold the call button for {holdSeconds} seconds (until its light blinks fast) to mark the call attended. A Cancel button closes the calls of its {activeMode().place.toLowerCase()}.
        </div>
      ) : null}

      {attending ? (
        <Sheet onClose={() => setAttending(null)} subtitle="Marks the call attended with the time and your name" title={`Attend ${bedLabel(attending.bedId, attending.remoteName)}`}>
          <div className="sb-field" style={{ marginBottom: 0 }}>
            <label>
              <FiUser size={12} /> Your name (saved on this phone)
            </label>
            <input maxLength={23} onChange={(e) => setNurse(e.target.value)} placeholder={activeMode().staffExample} type="text" value={nurse} />
          </div>
          {error ? <div className="nc-error">{error}</div> : null}
          <button className="sb-btn primary" disabled={busy} onClick={() => void attend(attending)} type="button">
            <FiCheck size={15} /> {busy ? "Saving…" : "Mark attended"}
          </button>
        </Sheet>
      ) : null}
    </>
  );
}
