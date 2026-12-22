import { useEffect, useState } from "react";
import { FiDownload, FiX } from "react-icons/fi";
import { Capacitor, registerPlugin } from "@capacitor/core";

/** Google Play in-app updates (AppUpdatePlugin.java). Only answers for apps installed from Play. */
type AppUpdatePlugin = {
  check(): Promise<{ available: boolean; availableVersionCode?: number }>;
  start(): Promise<void>;
};
const AppUpdate = registerPlugin<AppUpdatePlugin>("AppUpdate");

const DISMISSED = "smartcall:update-dismissed";
const CHECK_EVERY_MS = 6 * 60 * 60 * 1000;
const LATER_MS = 3 * 24 * 60 * 60 * 1000;

/**
 * "New version available" bar: asks Google Play on start and every 6 h.
 * Update opens Play's update screen; "Later" hides that version for 3 days.
 */
export function UpdateBanner() {
  const [code, setCode] = useState<number | null>(null);

  useEffect(() => {
    if (Capacitor.getPlatform() !== "android") return;
    let stopped = false;
    const check = () =>
      void AppUpdate.check()
        .then((r) => {
          if (stopped || !r.available) return;
          const next = r.availableVersionCode ?? 0;
          const [hidden, until] = (localStorage.getItem(DISMISSED) ?? "").split(":").map(Number);
          if (hidden === next && Date.now() < (until ?? 0)) return;
          setCode(next);
        })
        .catch(() => undefined);
    check();
    const timer = setInterval(check, CHECK_EVERY_MS);
    return () => {
      stopped = true;
      clearInterval(timer);
    };
  }, []);

  if (code === null) return null;
  const later = () => {
    localStorage.setItem(DISMISSED, `${code}:${Date.now() + LATER_MS}`);
    setCode(null);
  };
  return (
    <div className="nc-update" role="status">
      <div className="body">
        <div className="t">New version available</div>
        <div className="s">Update from Google Play. Your receivers stay set up.</div>
      </div>
      <button className="sb-btn primary" onClick={() => void AppUpdate.start()} type="button">
        <FiDownload size={14} /> Update
      </button>
      <button aria-label="Later" className="nc-update-x" onClick={later} type="button">
        <FiX size={16} />
      </button>
    </div>
  );
}
