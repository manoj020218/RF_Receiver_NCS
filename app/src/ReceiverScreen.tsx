import { useCallback, useEffect, useState } from "react";
import { FiActivity, FiClock, FiGrid, FiSettings } from "react-icons/fi";

import type { NurseSettings } from "./api";
import { refreshWatch } from "./backgroundAlerts";
import { activeMode, hasRememberedMode, isServiceMode, rememberedMode, setActiveMode, type ServiceMode } from "./modes";
import { ModePicker } from "./ModePicker";
import { Sheet } from "./Sheet";
import { useBackHandler } from "./backButton";
import { BedsTab } from "./BedsTab";
import { CallsTab } from "./CallsTab";
import { HistoryTab } from "./HistoryTab";
import type { SavedReceiver } from "./saved";
import { SettingsTab } from "./SettingsTab";
import { useReceiver } from "./useReceiver";
import { PinPrompt } from "./AccessPin";

type Tab = "calls" | "beds" | "history" | "settings";

export function ReceiverScreen({
  receiver,
  onSwitch,
  onForget
}: {
  receiver: SavedReceiver;
  onSwitch: () => void;
  onForget: () => void;
}) {
  const live = useReceiver(receiver);
  const [tab, setTab] = useState<Tab>("calls");
  const [settings, setSettings] = useState<NurseSettings | null>(null);
  const [mode, setMode] = useState<ServiceMode>(() => rememberedMode(receiver.deviceId));
  const [askMode, setAskMode] = useState(false);
  const [modeBusy, setModeBusy] = useState(false);
  setActiveMode(mode); // words for this render (module-level, read by labels)

  // The receiver's mode wins: every phone shows the same words.
  useEffect(() => {
    if (!settings) return;
    const fromReceiver = isServiceMode(settings.mode) ? settings.mode : "hospital";
    const firstTime = !hasRememberedMode(receiver.deviceId);
    setActiveMode(fromReceiver, receiver.deviceId);
    if (fromReceiver !== mode) {
      setMode(fromReceiver);
      refreshWatch();
    }
    if (firstTime && settings.mode !== undefined) setAskMode(true);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [settings]);

  const chooseMode = useCallback(
    async (next: ServiceMode) => {
      setModeBusy(true);
      try {
        setSettings(await live.api.saveSettings({ mode: next }));
        setAskMode(false);
      } catch {
        // Stays open; the user can try again.
      } finally {
        setModeBusy(false);
      }
    },
    [live.api]
  );

  const loadSettings = useCallback(async () => {
    try {
      setSettings(await live.api.settings());
    } catch {
      // Shown as "not loaded" in Settings; retried when the link comes back.
    }
  }, [live.api]);

  useEffect(() => {
    if (live.link === "online" && !settings) void loadSettings();
  }, [live.link, settings, loadSettings]);

  useBackHandler(tab !== "calls", () => setTab("calls"));

  const wards = settings?.wards ?? [];

  return (
    <div className="sb-page">
      <div className="sb-tabs">
        <button className={tab === "calls" ? "on" : ""} onClick={() => setTab("calls")} type="button">
          <FiActivity size={13} /> Calls{live.calls.length ? ` (${live.calls.length})` : ""}
        </button>
        <button className={tab === "beds" ? "on" : ""} onClick={() => setTab("beds")} type="button">
          <FiGrid size={13} /> {activeMode().place}s
        </button>
        <button className={tab === "history" ? "on" : ""} onClick={() => setTab("history")} type="button">
          <FiClock size={13} /> History
        </button>
        <button className={tab === "settings" ? "on" : ""} onClick={() => setTab("settings")} type="button">
          <FiSettings size={13} /> Settings
        </button>
      </div>

      {live.locked ? <PinPrompt live={live} onSaved={() => undefined} receiver={receiver} /> : null}
      {tab === "calls" ? <CallsTab holdSeconds={settings?.holdAttendSeconds ?? 2} live={live} receiver={receiver} wards={wards} onSwitch={onSwitch} /> : null}
      {tab === "beds" ? <BedsTab live={live} wards={wards} /> : null}
      {tab === "history" ? <HistoryTab live={live} tz={live.status?.time?.tzOffsetMinutes ?? settings?.tzOffsetMinutes ?? 330} /> : null}
      {tab === "settings" ? (
        <SettingsTab
          live={live}
          onForget={onForget}
          onSaved={setSettings}
          mode={mode}
          onMode={chooseMode}
          modeBusy={modeBusy}
          receiver={receiver}
          reload={loadSettings}
          settings={settings}
        />
      ) : null}

      {askMode ? (
        <Sheet onClose={() => setAskMode(false)} subtitle="Sets the words on every phone. Change it later in Settings." title="What is this receiver for?">
          <ModePicker disabled={modeBusy} onPick={(m) => void chooseMode(m)} value={mode} />
        </Sheet>
      ) : null}
    </div>
  );
}
