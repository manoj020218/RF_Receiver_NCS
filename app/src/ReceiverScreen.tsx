import { useCallback, useEffect, useState } from "react";
import { FiActivity, FiClock, FiGrid, FiSettings } from "react-icons/fi";

import type { NurseSettings } from "./api";
import { useBackHandler } from "./backButton";
import { BedsTab } from "./BedsTab";
import { CallsTab } from "./CallsTab";
import { HistoryTab } from "./HistoryTab";
import type { SavedReceiver } from "./saved";
import { SettingsTab } from "./SettingsTab";
import { useReceiver } from "./useReceiver";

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
          <FiGrid size={13} /> Beds
        </button>
        <button className={tab === "history" ? "on" : ""} onClick={() => setTab("history")} type="button">
          <FiClock size={13} /> History
        </button>
        <button className={tab === "settings" ? "on" : ""} onClick={() => setTab("settings")} type="button">
          <FiSettings size={13} /> Settings
        </button>
      </div>

      {tab === "calls" ? <CallsTab holdSeconds={settings?.holdAttendSeconds ?? 10} live={live} receiver={receiver} wards={wards} onSwitch={onSwitch} /> : null}
      {tab === "beds" ? <BedsTab live={live} wards={wards} /> : null}
      {tab === "history" ? <HistoryTab live={live} tz={live.status?.time?.tzOffsetMinutes ?? settings?.tzOffsetMinutes ?? 330} /> : null}
      {tab === "settings" ? (
        <SettingsTab
          live={live}
          onForget={onForget}
          onSaved={setSettings}
          receiver={receiver}
          reload={loadSettings}
          settings={settings}
        />
      ) : null}
    </div>
  );
}
