import { useCallback, useEffect, useState } from "react";
import { FiRefreshCw } from "react-icons/fi";

import { buttonTypeLabel, type AttendMethod, type HistoryEntry } from "./api";
import { bedLabel, clockTime, dayLabel, duration } from "./format";
import type { Live } from "./useReceiver";

const METHOD: Record<AttendMethod, string> = {
  hold: "button held",
  button: "Cancel button",
  app: "from app",
  web: "from web page",
  remote: "from server",
  unknown: ""
};

export function HistoryTab({ live, tz }: { live: Live; tz: number }) {
  const [history, setHistory] = useState<HistoryEntry[] | null>(null);
  const [error, setError] = useState("");

  const load = useCallback(async () => {
    setError("");
    try {
      const list = await live.api.history();
      setHistory([...list].sort((a, b) => (b.attendedAt || 0) - (a.attendedAt || 0)));
    } catch (e) {
      setError(e instanceof Error ? e.message : "Could not load history");
    }
  }, [live.api]);

  useEffect(() => {
    void load();
  }, [load]);

  const timed = (history ?? []).filter((h) => h.responseDurationMs > 0);
  const average = timed.length ? timed.reduce((s, h) => s + h.responseDurationMs, 0) / timed.length : 0;
  const late = (history ?? []).filter((h) => h.overdue).length;

  let lastDay = "";

  return (
    <>
      <div className="sb-stats">
        <div className="sb-stat">
          <div className="k">Average response</div>
          <div className="v">{timed.length ? duration(average) : "—"}</div>
        </div>
        <div className="sb-stat">
          <div className="k">Late calls</div>
          <div className="v">
            {late} / {history?.length ?? 0}
          </div>
        </div>
      </div>

      <div className="sb-sec">
        <h3>Attended calls</h3>
        <button aria-label="Refresh" className="sb-iconbtn" onClick={() => void load()} type="button">
          <FiRefreshCw size={14} />
        </button>
      </div>

      {error ? <div className="nc-error">{error}</div> : null}
      {history && history.length === 0 ? <div className="sb-empty">No attended calls yet.</div> : null}

      {history && history.length ? (
        <div className="sb-card">
          {history.map((h) => {
            const day = dayLabel(h.attendedAt, tz);
            const showDay = day !== lastDay;
            lastDay = day;
            return (
              <div key={h.callId}>
                {showDay && day ? <div className="nc-dayhead">{day}</div> : null}
                <div className="sb-row">
                  <div className={`swatch ${h.overdue ? "nc-late-swatch" : ""}`}>{h.bedId || "?"}</div>
                  <div className="body">
                    <div className="t">
                      {bedLabel(h.bedId, h.remoteName)}
                      {h.wardId ? <span className="nc-muted"> · {h.wardId}</span> : null}
                    </div>
                    <div className="s">
                      {buttonTypeLabel(h.buttonType)} · called {clockTime(h.createdAt, tz) || "—"} · attended {clockTime(h.attendedAt, tz) || "—"}
                    </div>
                    <div className="s">
                      {h.attendedBy ? `${h.attendedBy}, ` : ""}
                      {METHOD[h.attendMethod] ?? ""}
                      {h.pressCount > 1 ? ` · pressed ${h.pressCount}×` : ""}
                    </div>
                  </div>
                  <div className="r">
                    <span className={`nc-resp ${h.overdue ? "late" : ""}`}>{duration(h.responseDurationMs)}</span>
                  </div>
                </div>
              </div>
            );
          })}
        </div>
      ) : null}
      <div className="sb-info">The receiver keeps the last 50 attended calls.</div>
    </>
  );
}
