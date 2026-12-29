import { useEffect, useState } from "react";
import { FiBattery, FiBell, FiInfo, FiPlus, FiSave, FiTrash2, FiWifi, FiZap } from "react-icons/fi";

import { AUTOSTART_BRANDS, testCallSound, getOfflineAlert, setOfflineAlert, type OfflineAlert, type OfflineAlertMode, backgroundState, backgroundSupported, backgroundWanted, openAutostartSettings, openBatterySettings, refreshWatch, setBackgroundWanted } from "./backgroundAlerts";

import type { NurseSettings, RelayMode } from "./api";
import { clockTime, dayLabel } from "./format";
import { compareVersions } from "./MaintenanceSection";
import { CloudSection } from "./CloudSection";
import { AccessPinSection } from "./AccessPin";
import { MaintenanceSection } from "./MaintenanceSection";
import { activeMode, type ServiceMode } from "./modes";
import { ModePicker } from "./ModePicker";
import { checkNumber } from "./numberInput";
import type { SavedReceiver } from "./saved";
import type { Live } from "./useReceiver";

const MODES: Array<{ value: RelayMode; label: string; hint: string }> = [
  { value: "pulse", label: "Short pulse", hint: "Relay clicks on briefly for each call (siren/strobe with its own timer)" },
  { value: "timed", label: "On for a time", hint: "Relay stays on for a set time after each call" },
  { value: "until_attended", label: "Until attended", hint: "Relay stays on while any call is waiting (with a safety time limit)" },
  { value: "off", label: "Off", hint: "Relay never switches (display or phones only)" }
];

const SOURCE: Record<string, string> = { internet: "internet time", phone_or_pc: "set from a phone", not_set: "not set" };

export function SettingsTab({
  live,
  receiver,
  settings,
  reload,
  onSaved,
  onForget,
  mode,
  onMode,
  modeBusy
}: {
  live: Live;
  receiver: SavedReceiver;
  settings: NurseSettings | null;
  reload: () => Promise<void>;
  onSaved: (s: NurseSettings) => void;
  onForget: () => void;
  mode: ServiceMode;
  onMode: (m: ServiceMode) => Promise<void>;
  modeBusy: boolean;
}) {
  const [draft, setDraft] = useState<NurseSettings | null>(settings);
  const [newWard, setNewWard] = useState("");
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState<{ ok: boolean; text: string } | null>(null);
  const [ssid, setSsid] = useState("");
  const [password, setPassword] = useState("");
  /** Number fields holding a value the receiver would refuse: nothing is saved until they are corrected. */
  const [invalid, setInvalid] = useState<string[]>([]);
  const [confirmForget, setConfirmForget] = useState(false);
  const [modeError, setModeError] = useState("");

  // Home care needs receiver firmware 0.4.1+ (older receivers refuse the mode).
  async function pickMode(m: ServiceMode) {
    setModeError("");
    if (m === "home") {
      const device = await live.api.device().catch(() => null);
      if (device && (compareVersions("0.4.1", device.firmwareVersion) ?? 0) > 0) {
        setModeError("Home care needs receiver firmware 0.4.1. Update it first (Receiver firmware, below), then choose again.");
        return;
      }
    }
    await onMode(m);
  }
  const [bgOn, setBgOn] = useState(backgroundWanted());
  const [bgRunning, setBgRunning] = useState(false);
  const [batteryRestricted, setBatteryRestricted] = useState(false);
  const [maker, setMaker] = useState("");
  const [offline, setOffline] = useState<OfflineAlert>({ mode: "sound", snoozedUntil: 0 });
  useEffect(() => {
    void getOfflineAlert().then(setOffline);
  }, []);
  const updateOffline = (o: { mode?: OfflineAlertMode; snoozeHours?: number; alarmSound?: "alarm" | "gentle" }) => {
    void setOfflineAlert(o).then((r) => r && setOffline(r));
  };
  const offlineSnoozed = offline.snoozedUntil > Date.now();

  // Re-read when coming back from Android's battery screen.
  useEffect(() => {
    const read = () =>
      void backgroundState().then((s) => {
        setBgRunning(Boolean(s?.running));
        setBatteryRestricted(Boolean(s?.batteryRestricted));
        setMaker(s?.manufacturer ?? "");
      });
    read();
    const t = setInterval(read, 3000);
    return () => clearInterval(t);
  }, []);

  useEffect(() => setDraft(settings), [settings]);
  useEffect(() => {
    if (!settings) void reload();
  }, [settings, reload]);

  if (!draft)
    return (
      <>
        <div className="sb-empty">{live.link === "offline" ? "Receiver not reachable." : "Loading settings…"}</div>
        <div className="sb-danger">
          <h4>Remove from this phone</h4>
          <p>For a receiver that was replaced or moved. You can add it again later.</p>
          {confirmForget ? (
            <button className="sb-btn danger" onClick={onForget} type="button">
              <FiTrash2 size={14} /> Yes, remove
            </button>
          ) : (
            <button className="sb-btn ghost" onClick={() => setConfirmForget(true)} type="button">
              Remove receiver from this phone
            </button>
          )}
        </div>
      </>
    );

  const relay = draft.relay;
  const markInvalid = (field: string, bad: boolean) =>
    setInvalid((all) => (all.includes(field) === bad ? all : bad ? [...all, field] : all.filter((f) => f !== field)));
  const setRelay = (patch: Partial<NurseSettings["relay"]>) => setDraft({ ...draft, relay: { ...relay, ...patch } });
  const changed = JSON.stringify(draft) !== JSON.stringify(settings);

  async function run(label: string, action: () => Promise<unknown>) {
    setBusy(true);
    setMessage(null);
    try {
      await action();
      setMessage({ ok: true, text: label });
    } catch (e) {
      setMessage({ ok: false, text: e instanceof Error ? e.message : "Failed" });
    } finally {
      setBusy(false);
    }
  }

  const save = () =>
    run("Settings saved on the receiver", async () => {
      const saved = await live.api.saveSettings({
        relay: draft.relay,
        holdAttendSeconds: draft.holdAttendSeconds,
        overdueMinutes: draft.overdueMinutes,
        wards: draft.wards
      });
      onSaved(saved);
    });

  function addWard() {
    const name = newWard.trim().slice(0, 15);
    if (!name || !draft || draft.wards.includes(name) || draft.wards.length >= 8) return;
    setDraft({ ...draft, wards: [...draft.wards, name] });
    setNewWard("");
  }

  const time = live.status?.time;
  const st = live.status;

  // Shown in the siren card too: the only Save was far below it, so changes were left unsaved.
  const saveBar = (
    <>
      {message ? <div className={message.ok ? "nc-ok" : "nc-error"}>{message.text}</div> : null}
      {changed || invalid.length ? (
        <div className="nc-hint" style={{ margin: "8px 0" }}>
          {invalid.length ? `Not saved. Correct: ${invalid.join(", ")}.` : "Changed, but not on the receiver yet. Tap Save settings."}
        </div>
      ) : null}
      <button className="sb-btn primary" disabled={!changed || busy || invalid.length > 0} onClick={() => void save()} type="button">
        <FiSave size={15} /> Save settings
      </button>
    </>
  );

  return (
    <>
      <div className="sb-sec">
        <h3>Used for</h3>
      </div>
      <div className="sb-card nc-pad">
        {settings && settings.mode === undefined ? (
          <div className="nc-hint">Update the receiver (below) to choose Hotel, Restaurant, Office or Home care mode.</div>
        ) : (
          <ModePicker disabled={modeBusy || live.link !== "online"} onPick={(m) => void pickMode(m)} value={mode} />
        )}
        {modeError ? <div className="nc-error">{modeError}</div> : null}
      </div>

      {/* Home care: alerts away from home are the main point, so they come first. */}
      {mode === "home" ? <CloudSection live={live} receiver={receiver} /> : null}

      {backgroundSupported() ? (
        <>
          <div className="sb-sec">
            <h3>This phone</h3>
          </div>
          <div className="sb-card nc-pad">
            <div className="nc-toggle">
              <span>
                <FiBell size={13} style={{ verticalAlign: -2, marginRight: 6 }} />
                Ring when the app is closed
              </span>
              <button
                aria-checked={bgOn}
                aria-label="Ring when the app is closed"
                className={`sb-switch ${bgOn ? "on" : ""}`}
                onClick={() => {
                  setBgOn(!bgOn);
                  void setBackgroundWanted(!bgOn);
                }}
                role="switch"
                type="button"
              />
            </div>
            <div className="nc-hint">
              {bgOn
                ? bgRunning
                  ? "Listening in the background: a new call rings the alarm even with the phone locked or on silent. Keep the phone charging at the service desk."
                  : "Starting…"
                : "Off: calls ring only while the app is open on screen."}
            </div>
            {bgOn && (batteryRestricted || AUTOSTART_BRANDS.includes(maker)) ? (
              <>
                <div className="nc-error">Battery saving may stop the alarm after a while. Allow the app to run in the background.</div>
                <button className="sb-btn ghost" onClick={openBatterySettings} type="button">
                  <FiBattery size={14} /> Allow background running
                </button>
              </>
            ) : null}
            {bgOn && AUTOSTART_BRANDS.includes(maker) ? (
              <div className="sc-steps">
                <b>On this {maker.charAt(0).toUpperCase() + maker.slice(1)} phone, also:</b>
                <ol>
                  <li>Turn on <b>Autostart</b> for SmartCall (button below).</li>
                  <li>Battery saver: <b>No restrictions</b> (button above).</li>
                  <li>Open Recents, <b>long-press the SmartCall card</b> and tap the <b>padlock</b> (Xiaomi: or Security › gear › Boost speed › Lock apps). Then “clear all” never stops the alarm.</li>
                </ol>
                <button className="sb-btn ghost" onClick={openAutostartSettings} type="button">
                  Open Autostart settings
                </button>
              </div>
            ) : null}
            <div style={{ marginTop: 14, marginBottom: 6, fontWeight: 700, fontSize: 13 }}>Call sound</div>
            <div className="sb-chiprow">
              {([
                ["alarm", "Alarm"],
                ["gentle", "Gentle chime"],
              ] as const).map(([m, label]) => (
                <button className={`sb-pickchip ${(offline.alarmSound ?? "alarm") === m ? "on" : ""}`} key={m} onClick={() => updateOffline({ alarmSound: m })} type="button">
                  {label}
                </button>
              ))}
              <button className="sb-pickchip" onClick={testCallSound} type="button">
                <FiBell size={12} /> Test sound
              </button>
            </div>
            <div className="nc-hint">
              Busy shift? The full sound plays at most once a minute. More calls in that minute give a short chime;
              repeat presses and reminders chime at most every 30 seconds. Every call still shows on screen.
            </div>
            <div style={{ marginTop: 14, marginBottom: 6, fontWeight: 700, fontSize: 13 }}>When the receiver is not reachable</div>
            <div className="sb-chiprow">
              {([
                ["sound", "Alert once"],
                ["silent", "Silent notice"],
                ["off", "Don't alert"],
              ] as const).map(([m, label]) => (
                <button className={`sb-pickchip ${offline.mode === m ? "on" : ""}`} key={m} onClick={() => updateOffline({ mode: m })} type="button">
                  {label}
                </button>
              ))}
            </div>
            <div className="nc-hint">
              {offline.mode === "sound"
                ? "After 2 minutes out of reach the phone sounds once; it stays quiet for the next 12 hours (lunch break, going home)."
                : offline.mode === "silent"
                  ? "Only a silent notification, no sound."
                  : "No notice when the phone loses the receiver. Calls still ring whenever the phone can reach it."}
            </div>
            {offline.mode !== "off" ? (
              offlineSnoozed ? (
                <button className="sb-btn ghost" onClick={() => updateOffline({ snoozeHours: 0 })} type="button">
                  Snoozed until {new Date(offline.snoozedUntil).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit" })} · turn back on
                </button>
              ) : (
                <div className="sb-chiprow">
                  {[1, 8, 12].map((h) => (
                    <button className="sb-pickchip" key={h} onClick={() => updateOffline({ snoozeHours: h })} type="button">
                      Snooze {h} h
                    </button>
                  ))}
                </div>
              )
            ) : null}
            {bgOn && !bgRunning ? (
              <button className="sb-btn ghost" onClick={refreshWatch} style={{ marginTop: 8 }} type="button">
                Start listening again
              </button>
            ) : null}
          </div>
        </>
      ) : null}

      <div className="sb-sec">
        <h3>Siren / strobe relay</h3>
      </div>
      <div className="sb-card nc-pad">
        <div className="sb-chiprow">
          {MODES.map((m) => (
            <button className={`sb-pickchip ${relay.mode === m.value ? "on" : ""}`} key={m.value} onClick={() => setRelay({ mode: m.value })} type="button">
              {m.label}
            </button>
          ))}
        </div>
        <div className="nc-hint" style={{ marginBottom: 12 }}>
          {MODES.find((m) => m.value === relay.mode)?.hint}
        </div>

        {relay.mode === "pulse" ? (
          <div className="nc-grid2">
            <NumberField onInvalid={markInvalid} label="Pulse length (seconds)" max={10} min={0.05} onChange={(v) => setRelay({ pulseMs: Math.round(v * 1000) })} step={0.1} value={relay.pulseMs / 1000} />
            <NumberField onInvalid={markInvalid} label="Pulses per call" max={20} min={1} onChange={(v) => setRelay({ pulseCount: Math.round(v) })} step={1} value={relay.pulseCount} />
            {relay.pulseCount > 1 ? (
              <NumberField onInvalid={markInvalid} label="Gap between pulses (s)" max={10} min={0.05} onChange={(v) => setRelay({ pulseGapMs: Math.round(v * 1000) })} step={0.1} value={relay.pulseGapMs / 1000} />
            ) : null}
          </div>
        ) : null}
        {relay.mode === "pulse" ? <div className="nc-hint">Longer than 10 seconds? Choose “On for a time”.</div> : null}
        {relay.mode === "timed" || relay.mode === "until_attended" ? (
          <NumberField
            key={relay.mode}
            onInvalid={markInvalid}
            label={relay.mode === "timed" ? "On time (seconds)" : "Safety limit (seconds, 0 = none)"}
            max={3600}
            min={relay.mode === "timed" ? 1 : 0}
            onChange={(v) => setRelay({ onSeconds: Math.round(v) })}
            step={5}
            value={relay.onSeconds}
          />
        ) : null}

        {relay.mode !== "off" ? (
          <>
            <Toggle label="Again when the button is pressed again" on={relay.onRepeat} set={(v) => setRelay({ onRepeat: v })} />
            <Toggle label="Again when a call becomes late" on={relay.onOverdue} set={(v) => setRelay({ onOverdue: v })} />
          </>
        ) : null}

        {saveBar}

        <button
          className="sb-btn ghost"
          disabled={busy || live.link !== "online"}
          onClick={() => void run("Relay test sent: the siren/strobe should switch now", () => live.api.relayTest())}
          style={{ marginTop: 8 }}
          type="button"
        >
          <FiZap size={14} /> Test relay now (3 seconds)
        </button>
        <div className="nc-hint">The test always runs 3 seconds, to check the wiring. The time set above is used for real calls.</div>
      </div>

      <div className="sb-sec">
        <h3>Calls</h3>
      </div>
      <div className="sb-card nc-pad">
        <div className="nc-grid2">
          <NumberField onInvalid={markInvalid} label="Hold button to attend (s)" max={30} min={0} onChange={(v) => setDraft({ ...draft, holdAttendSeconds: Math.round(v) })} step={1} value={draft.holdAttendSeconds} />
          <NumberField onInvalid={markInvalid} label="Call is late after (min)" max={60} min={0} onChange={(v) => setDraft({ ...draft, overdueMinutes: Math.round(v) })} step={1} value={draft.overdueMinutes} />
        </div>
        <div className="nc-hint">0 switches the feature off.</div>
      </div>

      <div className="sb-sec">
        <h3>{activeMode().areas}</h3>
        <span className="nc-hint">{draft.wards.length} / 8</span>
      </div>
      <div className="sb-card nc-pad">
        {draft.wards.length === 0 ? <div className="nc-hint" style={{ marginBottom: 10 }}>One {activeMode().area.toLowerCase()} needs no setup. Add {activeMode().areas.toLowerCase()} if this receiver covers more than one.</div> : null}
        <div className="sb-chiprow">
          {draft.wards.map((w) => (
            <button className="sb-pickchip" key={w} onClick={() => setDraft({ ...draft, wards: draft.wards.filter((x) => x !== w) })} type="button">
              {w} <FiTrash2 size={11} />
            </button>
          ))}
        </div>
        {draft.wards.length < 8 ? (
          <div className="nc-inline">
            <input maxLength={15} onChange={(e) => setNewWard(e.target.value)} onKeyDown={(e) => e.key === "Enter" && addWard()} placeholder={activeMode().areaExample} type="text" value={newWard} />
            <button className="sb-iconbtn" disabled={!newWard.trim()} onClick={addWard} type="button">
              <FiPlus size={16} />
            </button>
          </div>
        ) : null}
      </div>

      {saveBar}

      <div className="sb-sec" style={{ marginTop: 22 }}>
        <h3>Receiver</h3>
      </div>
      <div className="sb-card">
        <InfoRow label="Clock" value={time?.epoch ? `${dayLabel(time.epoch, time.tzOffsetMinutes)} ${clockTime(time.epoch, time.tzOffsetMinutes)} · ${SOURCE[time.source] ?? time.source}` : "Not set"} />
        <InfoRow label="Address" value={live.host} />
        <InfoRow label="Wi-Fi" value={st?.wifiConnected ? `${st.stationSsid ?? ""} ${st.stationIp ? `(${st.stationIp})` : ""}` : "Not connected"} />
        <InfoRow label="Buttons learned" value={String(st?.pairedRemotes ?? "—")} />
        <InfoRow label="Device" value={receiver.deviceId} />
      </div>

      <AccessPinSection live={live} receiver={receiver} />

      <div className="sb-sec">
        <h3>Join the building Wi-Fi</h3>
      </div>
      <div className="sb-card nc-pad">
        <div className="nc-hint" style={{ marginBottom: 10 }}>
          Lets every phone on the same Wi-Fi see calls, and gives the receiver internet time. Its own Wi-Fi keeps working for setup.
        </div>
        <div className="sb-field">
          <label>
            <FiWifi size={12} /> Wi-Fi name
          </label>
          <input onChange={(e) => setSsid(e.target.value)} type="text" value={ssid} />
        </div>
        <div className="sb-field">
          <label>Password</label>
          <input onChange={(e) => setPassword(e.target.value)} type="password" value={password} />
        </div>
        <button
          className="sb-btn ghost"
          disabled={busy || !ssid.trim()}
          onClick={() => void run("Receiver is joining the Wi-Fi. Its address shows above in a minute.", () => live.api.joinWifi(ssid.trim(), password))}
          type="button"
        >
          <FiWifi size={14} /> Connect receiver to this Wi-Fi
        </button>
      </div>

      {mode !== "home" ? <CloudSection live={live} receiver={receiver} /> : null}

      <MaintenanceSection live={live} />

      <div className="sb-danger">
        <h4>Remove from this phone</h4>
        <p>The receiver keeps its buttons and settings. You can add it again later.</p>
        {confirmForget ? (
          <button className="sb-btn danger" onClick={onForget} type="button">
            <FiTrash2 size={14} /> Yes, remove
          </button>
        ) : (
          <button className="sb-btn ghost" onClick={() => setConfirmForget(true)} type="button">
            Remove receiver from this phone
          </button>
        )}
      </div>

      <div className="sb-info">
        <FiInfo size={14} style={{ flex: "0 0 auto" }} />
        <span>Jenix SmartCall app {__APP_VERSION__}. Works without internet; only “Alerts away from home” uses it.</span>
      </div>
    </>
  );
}

function NumberField({
  label,
  value,
  min,
  max,
  step,
  onChange,
  onInvalid
}: {
  label: string;
  value: number;
  min: number;
  max: number;
  step: number;
  onChange: (v: number) => void;
  onInvalid: (field: string, bad: boolean) => void;
}) {
  const [text, setText] = useState(String(value));
  useEffect(() => setText(String(value)), [value]);
  const checked = checkNumber(text, min, max);
  const error = "error" in checked ? checked.error : "";
  useEffect(() => {
    onInvalid(label, error !== "");
    return () => onInvalid(label, false);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [label, error]);
  return (
    <div className="sb-field">
      <label>{label}</label>
      <input
        aria-invalid={error !== ""}
        inputMode="decimal"
        max={max}
        min={min}
        onBlur={() => text.trim() === "" && setText(String(value))}
        onChange={(e) => {
          setText(e.target.value);
          const next = checkNumber(e.target.value, min, max);
          if ("value" in next) onChange(next.value);
        }}
        step={step}
        type="number"
        value={text}
      />
      {error ? <div className="nc-error">{error}</div> : null}
    </div>
  );
}

function Toggle({ label, on, set }: { label: string; on: boolean; set: (v: boolean) => void }) {
  return (
    <div className="nc-toggle">
      <span>{label}</span>
      <button aria-checked={on} aria-label={label} className={`sb-switch ${on ? "on" : ""}`} onClick={() => set(!on)} role="switch" type="button" />
    </div>
  );
}

function InfoRow({ label, value }: { label: string; value: string }) {
  return (
    <div className="sb-row">
      <div className="body">
        <div className="s">{label}</div>
        <div className="t">{value}</div>
      </div>
    </div>
  );
}
