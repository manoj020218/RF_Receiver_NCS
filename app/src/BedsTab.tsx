import { useCallback, useEffect, useRef, useState } from "react";
import { FiEdit2, FiPlus, FiRadio, FiTrash2 } from "react-icons/fi";

import { buttonTypeLabel, type Remote, type RemoteDetails } from "./api";
import { bedLabel } from "./format";
import { activeMode, buttonChoices } from "./modes";
import { Sheet } from "./Sheet";
import type { Live } from "./useReceiver";

const MAX_BEDS = 32;

type Editing = { mode: "add" } | { mode: "edit"; remote: Remote };
type LearnStep = "form" | "listening" | "heard" | "saving" | "saved";

const SAVE_ERRORS: Record<string, string> = {
  learning_duplicate: "That button is already set up. It shows in the list.",
  capacity_full: "This receiver already has 32 buttons.",
  no_learning_candidate: "No button press was heard. Try again."
};

export function BedsTab({ live, wards }: { live: Live; wards: string[] }) {
  const [remotes, setRemotes] = useState<Remote[] | null>(null);
  const [editing, setEditing] = useState<Editing | null>(null);
  const [error, setError] = useState("");

  const load = useCallback(async () => {
    try {
      const list = await live.api.remotes();
      setRemotes(list.sort((a, b) => a.bedId.localeCompare(b.bedId, undefined, { numeric: true })));
    } catch (e) {
      setError(e instanceof Error ? e.message : "Could not load buttons");
    }
  }, [live.api]);

  useEffect(() => {
    void load();
  }, [load]);

  const byWard = new Map<string, Remote[]>();
  for (const r of remotes ?? []) {
    const key = r.wardId || "";
    byWard.set(key, [...(byWard.get(key) ?? []), r]);
  }

  return (
    <>
      <div className="sb-sec">
        <h3>{activeMode().place} buttons ({remotes?.length ?? "…"} / {MAX_BEDS})</h3>
      </div>

      {remotes && remotes.length === 0 ? (
        <div className="sb-empty">No buttons yet. Add each {activeMode().place.toLowerCase()}'s call button once: the receiver learns it from one press. A remote with several buttons (Waiter / Bill / Water / Cancel) is added one button at a time.</div>
      ) : null}

      {[...byWard.entries()].map(([ward, list]) => (
        <div key={ward}>
          {byWard.size > 1 || ward ? <div className="nc-wardhead">{ward || `No ${activeMode().area.toLowerCase()}`}</div> : null}
          <div className="sb-card">
            {list.map((r) => (
              <div className="sb-row" key={r.slot}>
                <div className="swatch">{r.bedId || "?"}</div>
                <div className="body">
                  <div className="t">{bedLabel(r.bedId, r.name)}</div>
                  <div className="s">
                    {buttonTypeLabel(r.type)} · {r.pressCountLifetime} calls
                  </div>
                </div>
                <div className="r">
                  <button aria-label="Edit button" className="sb-iconbtn" onClick={() => setEditing({ mode: "edit", remote: r })} type="button">
                    <FiEdit2 size={14} />
                  </button>
                </div>
              </div>
            ))}
          </div>
        </div>
      ))}

      {error ? <div className="nc-error">{error}</div> : null}

      <button
        className="sb-btn primary"
        disabled={!remotes || remotes.length >= MAX_BEDS || live.link !== "online"}
        onClick={() => setEditing({ mode: "add" })}
        type="button"
      >
        <FiPlus size={15} /> Add a call button
      </button>

      {editing ? (
        <BedSheet
          editing={editing}
          live={live}
          onClose={() => setEditing(null)}
          onDone={() => {
            setEditing(null);
            void load();
          }}
          onSavedOne={() => void load()}
          suggestedBed={nextBedNumber(remotes ?? [])}
          wards={wards}
        />
      ) : null}
    </>
  );
}

function nextBedNumber(remotes: Remote[]): string {
  const numbers = remotes.map((r) => Number.parseInt(r.bedId, 10)).filter((n) => Number.isFinite(n));
  return String(numbers.length ? Math.max(...numbers) + 1 : 1);
}

function BedSheet({
  editing,
  live,
  wards,
  suggestedBed,
  onClose,
  onDone,
  onSavedOne
}: {
  editing: Editing;
  live: Live;
  wards: string[];
  suggestedBed: string;
  onClose: () => void;
  onDone: () => void;
  /** Add mode: one button saved, the sheet stays open for the next button of the same place. */
  onSavedOne: () => void;
}) {
  const existing = editing.mode === "edit" ? editing.remote : null;
  const [bedId, setBedId] = useState(existing?.bedId ?? suggestedBed);
  const [wardId, setWardId] = useState(existing?.wardId ?? wards[0] ?? "");
  const [type, setType] = useState(existing?.type && existing.type > 0 ? existing.type : activeMode().buttons[0]!);
  const [step, setStep] = useState<LearnStep>("form");
  const [error, setError] = useState("");
  const [confirmDelete, setConfirmDelete] = useState(false);
  const startedAt = useRef(0);
  const [savedTypes, setSavedTypes] = useState<number[]>([]);

  function anotherButton() {
    const used = [...savedTypes];
    const next = activeMode().buttons.find((t) => !used.includes(t)) ?? 8;
    setType(next);
    setError("");
    setStep("form");
  }

  const details: RemoteDetails = { name: bedLabel(bedId, ""), bedId: bedId.trim(), wardId, type };

  // While listening, the 2 s status poll tells when the receiver heard a new button.
  const status = live.status;
  useEffect(() => {
    if (step !== "listening" || !status) return;
    if (status.learningCandidateReady) setStep("heard");
    else if (!status.learningActive && Date.now() - startedAt.current > 3000) {
      setStep("form");
      setError("No new button was heard. If the button is already set up, it shows in the list instead.");
    }
  }, [step, status]);

  useEffect(() => {
    if (step === "heard") void save();
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [step]);

  async function startListening() {
    setError("");
    try {
      await live.api.learnStart();
      startedAt.current = Date.now();
      setStep("listening");
    } catch (e) {
      setError(e instanceof Error ? SAVE_ERRORS[e.message] ?? e.message : "Could not start");
    }
  }

  async function save() {
    setStep("saving");
    setError("");
    try {
      if (existing) {
        await live.api.updateRemote(existing.slot, details);
        onDone();
        return;
      }
      await live.api.saveRemote(details);
      setSavedTypes((t) => [...t, type]);
      onSavedOne();
      setStep("saved");
    } catch (e) {
      setError(e instanceof Error ? SAVE_ERRORS[e.message] ?? e.message : "Could not save");
      setStep("form");
    }
  }

  async function remove() {
    if (!existing) return;
    try {
      await live.api.deleteRemote(existing.slot);
      onDone();
    } catch (e) {
      setError(e instanceof Error ? e.message : "Could not remove");
    }
  }

  const seconds = status?.learningSecondsRemaining ?? 0;

  return (
    <Sheet onClose={onClose} title={existing ? `Edit ${bedLabel(existing.bedId, existing.name)}` : `Add a ${activeMode().place.toLowerCase()} button`}>
      {step === "saved" ? (
        <>
          <div className="nc-ok">
            Saved: {details.name} · {savedTypes.map((t) => buttonTypeLabel(t).replace(" (closes the call)", "")).join(", ")}
          </div>
          <div className="nc-hint">Does this remote have more buttons (Bill, Water, Cancel…)? Add each one for the same {activeMode().place.toLowerCase()}.</div>
          <button className="sb-btn primary" onClick={anotherButton} type="button">
            <FiPlus size={15} /> Add another button for {details.name}
          </button>
          <button className="sb-btn ghost" onClick={onDone} type="button">
            Done
          </button>
        </>
      ) : step === "listening" || step === "heard" || (step === "saving" && !existing) ? (
        <div className="nc-listen">
          <div className="nc-listen-ring">
            <FiRadio size={34} />
          </div>
          <b>{step === "listening" ? `Press the ${buttonTypeLabel(type).replace(" (closes the call)", "")} button for ${details.name} now` : "Button heard, saving…"}</b>
          {step === "listening" ? <span>Listening… {seconds} s</span> : null}
        </div>
      ) : (
        <>
          <div className="sb-field" style={{ marginBottom: 0 }}>
            <label>{activeMode().place} number</label>
            <input disabled={savedTypes.length > 0} maxLength={15} onChange={(e) => setBedId(e.target.value)} placeholder="e.g. 12" type="text" value={bedId} />
          </div>
          {wards.length ? (
            <div className="sb-field" style={{ marginBottom: 0 }}>
              <label>{activeMode().area}</label>
              <div className="sb-chiprow" style={{ marginBottom: 0 }}>
                {wards.map((w) => (
                  <button className={`sb-pickchip ${wardId === w ? "on" : ""}`} key={w} onClick={() => setWardId(w)} type="button">
                    {w}
                  </button>
                ))}
              </div>
            </div>
          ) : null}
          <div className="sb-field" style={{ marginBottom: 0 }}>
            <label>Button is for</label>
            <select onChange={(e) => setType(Number(e.target.value))} value={type}>
              {buttonChoices().map((t) => (
                <option key={t.value} value={t.value}>
                  {t.label}
                </option>
              ))}
            </select>
          </div>
          {error ? <div className="nc-error">{error}</div> : null}
          {existing ? (
            <>
              <button className="sb-btn primary" disabled={!bedId.trim() || step === "saving"} onClick={() => void save()} type="button">
                Save
              </button>
              {confirmDelete ? (
                <button className="sb-btn danger" onClick={() => void remove()} type="button">
                  <FiTrash2 size={14} /> Yes, remove this button
                </button>
              ) : (
                <button className="sb-btn ghost" onClick={() => setConfirmDelete(true)} type="button">
                  <FiTrash2 size={14} /> Remove button
                </button>
              )}
            </>
          ) : (
            <button className="sb-btn primary" disabled={!bedId.trim()} onClick={() => void startListening()} type="button">
              <FiRadio size={15} /> Next: press the button
            </button>
          )}
        </>
      )}
    </Sheet>
  );
}
