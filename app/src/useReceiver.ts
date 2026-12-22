import { useCallback, useEffect, useMemo, useRef, useState } from "react";

import { alarmLevel, diffCalls, forMyWards } from "./alerts";
import { notify, playAlarm, prepareNotifications } from "./alarm";
import { backgroundActive, watchReceiver, onDuty } from "./backgroundAlerts";
import { ApiError, buttonTypeLabel, HOTSPOT_HOST, receiverApi, type Call, type ReceiverApi, type Status } from "./api";
import { bedLabel, phoneTzMinutes } from "./format";
import { getMyWards, saveReceiver, type SavedReceiver } from "./saved";

const POLL_MS = 2000;
/** Push the phone's clock when the receiver has no internet time and is off by more than this. */
const CLOCK_DRIFT_S = 30;

export type Link = "connecting" | "online" | "offline";

/**
 * Live connection to one receiver: polls status + open calls every 2 s, tries the
 * other known address (hotspot <-> hospital Wi-Fi) when the current one stops
 * answering, keeps the receiver's clock set from the phone, and rings the alarm
 * for new / repeated / overdue calls of the wards this phone follows.
 */
export function useReceiver(saved: SavedReceiver) {
  const [host, setHost] = useState(saved.host);
  const [link, setLink] = useState<Link>("connecting");
  const [status, setStatus] = useState<Status | null>(null);
  const [calls, setCalls] = useState<Call[]>([]);
  /** The receiver answers 401: it has an access PIN this phone does not know (yet). */
  const [locked, setLocked] = useState(false);
  const previous = useRef<Call[] | null>(null);
  const failures = useRef(0);
  const clockChecked = useRef(false);
  const savedRef = useRef(saved);
  const hostRef = useRef(host);
  hostRef.current = host;
  /** Addresses checked to be this receiver (its /device ID): another receiver can answer at 192.168.4.1. */
  const verified = useRef(new Set<string>());

  const api: ReceiverApi = useMemo(() => receiverApi(host), [host]);

  const poll = useCallback(async () => {
    const current = hostRef.current;
    const client = receiverApi(current);
    try {
      if (!verified.current.has(current)) {
        const device = await client.probe();
        if (device.deviceId !== savedRef.current.deviceId) throw new Error(`another receiver (${device.deviceId}) at ${current}`);
        verified.current.add(current);
      }
      const [nextStatus, nextCalls] = await Promise.all([client.status(), client.calls()]);
      if (hostRef.current !== current) return;
      failures.current = 0;
      setLocked(false);
      setLink("online");
      setStatus(nextStatus);
      setCalls(nextCalls);

      const alerts = forMyWards(diffCalls(previous.current, nextCalls), getMyWards(savedRef.current.deviceId));
      previous.current = nextCalls;
      // With the background watch on, the service rings (once) for the app too.
      const quiet = backgroundActive() || !onDuty();
      const level = quiet ? "none" : alarmLevel(alerts);
      if (level !== "none") playAlarm(level);
      for (const alert of quiet ? [] : alerts) {
        const bed = bedLabel(alert.call.bedId, alert.call.remoteName);
        const ward = alert.call.wardId ? ` · ${alert.call.wardId}` : "";
        if (alert.kind === "new") void notify(`${bed} is calling`, `${buttonTypeLabel(alert.call.buttonType)}${ward}`);
        else if (alert.kind === "overdue") void notify(`${bed} still waiting`, `Not attended yet${ward}`);
      }

      // Remember the hospital Wi-Fi address so the phone finds the receiver off its hotspot too.
      const lanIp = nextStatus.stationIp;
      if (lanIp && lanIp !== savedRef.current.lanIp) {
        savedRef.current = { ...savedRef.current, lanIp };
        saveReceiver(savedRef.current);
        void watchReceiver(savedRef.current, current);
      }
      if (current !== savedRef.current.host) {
        savedRef.current = { ...savedRef.current, host: current };
        saveReceiver(savedRef.current);
      }

      if (!clockChecked.current && nextStatus.time) {
        clockChecked.current = true;
        const t = nextStatus.time;
        const phoneEpoch = Math.floor(Date.now() / 1000);
        const tz = phoneTzMinutes();
        const drift = Math.abs(t.epoch - phoneEpoch);
        if (t.source !== "internet" && (t.source === "not_set" || drift > CLOCK_DRIFT_S || t.tzOffsetMinutes !== tz)) {
          void client.setTime(phoneEpoch, tz).catch(() => undefined);
        } else if (t.tzOffsetMinutes !== tz && t.source === "internet") {
          void client.saveSettings({ tzOffsetMinutes: tz }).catch(() => undefined);
        }
      }
    } catch (error) {
      if (hostRef.current !== current) return;
      if (error instanceof ApiError && error.status === 401) {
        setLocked(true);
        setLink("online");
        return;
      }
      failures.current += 1;
      if (failures.current >= 2) {
        setLink("offline");
        clockChecked.current = false;
        // Try the other address the receiver is known by.
        const candidates = [savedRef.current.host, savedRef.current.lanIp, HOTSPOT_HOST].filter(
          (h, i, all): h is string => Boolean(h) && all.indexOf(h) === i
        );
        const next = candidates[(candidates.indexOf(current) + 1) % candidates.length];
        if (next && next !== current) setHost(next);
      }
    }
  }, []);

  // Keep the background watch on this receiver and its working address.
  useEffect(() => {
    prepareNotifications();
    void watchReceiver(savedRef.current, host);
  }, [host]);

  useEffect(() => {
    let stopped = false;
    let timer: ReturnType<typeof setTimeout>;
    const loop = async () => {
      await poll();
      if (!stopped) timer = setTimeout(loop, POLL_MS);
    };
    void loop();
    return () => {
      stopped = true;
      clearTimeout(timer);
    };
  }, [poll]);

  return { api, host, link, status, calls, locked, refresh: poll };
}
export type Live = ReturnType<typeof useReceiver>;
