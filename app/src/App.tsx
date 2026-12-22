import { useState } from "react";
import { FiChevronRight, FiCloud, FiPlus, FiRadio } from "react-icons/fi";

import { AddReceiverScreen } from "./AddReceiverScreen";
import { stopWatch } from "./backgroundAlerts";
import { useBackHandler } from "./backButton";
import { cloudHomes, type CloudHome } from "./cloud";
import { CloudHomeScreen } from "./CloudHomeScreen";
import { ReceiverScreen } from "./ReceiverScreen";
import { UpdateBanner } from "./UpdateBanner";
import { forgetReceiver, getLastReceiver, listReceivers, saveReceiver, setLastReceiver, type SavedReceiver } from "./saved";

type View =
  | { kind: "list" }
  | { kind: "add" }
  | { kind: "receiver"; receiver: SavedReceiver }
  | { kind: "cloud"; home: CloudHome };

/** Homes followed over the internet only (joined with a code, not set up on this phone). */
const awayHomes = (receivers: SavedReceiver[]) => cloudHomes().filter((h) => !receivers.some((r) => r.deviceId === h.deviceId));

function initialView(list: SavedReceiver[]): View {
  const away = awayHomes(list);
  if (list.length === 0 && away.length === 0) return { kind: "add" };
  const last = list.find((r) => r.deviceId === getLastReceiver());
  if (last) return { kind: "receiver", receiver: last };
  if (list.length === 1 && away.length === 0) return { kind: "receiver", receiver: list[0]! };
  if (list.length === 0 && away.length === 1) return { kind: "cloud", home: away[0]! };
  return { kind: "list" };
}

export function App() {
  return (
    <>
      <Views />
      <UpdateBanner />
    </>
  );
}

function Views() {
  const [receivers, setReceivers] = useState<SavedReceiver[]>(() => listReceivers());
  const [view, setView] = useState<View>(() => initialView(listReceivers()));
  const [, setTick] = useState(0); // re-read the followed homes after join / leave
  const away = awayHomes(receivers);
  const total = receivers.length + away.length;

  const open = (receiver: SavedReceiver) => {
    setLastReceiver(receiver.deviceId);
    setView({ kind: "receiver", receiver });
  };

  useBackHandler(view.kind !== "list" && total > 0 && !(view.kind === "receiver" && total === 1), () => setView({ kind: "list" }));

  if (view.kind === "add") {
    return (
      <AddReceiverScreen
        onAdded={(receiver) => {
          // Re-adding a known receiver keeps the name given before.
          const known = listReceivers().find((r) => r.deviceId === receiver.deviceId);
          const merged = known ? { ...known, host: receiver.host, lanIp: receiver.lanIp ?? known.lanIp } : receiver;
          setReceivers(saveReceiver(merged));
          open(merged);
        }}
        onBack={total ? () => setView({ kind: "list" }) : undefined}
        onJoined={(home) => {
          setTick((t) => t + 1);
          setView({ kind: "cloud", home });
        }}
      />
    );
  }

  if (view.kind === "receiver") {
    return (
      <ReceiverScreen
        key={view.receiver.deviceId}
        onForget={() => {
          void stopWatch();
          const next = forgetReceiver(view.receiver.deviceId);
          setReceivers(next);
          setView(next.length || awayHomes(next).length ? { kind: "list" } : { kind: "add" });
        }}
        onSwitch={() => setView({ kind: "list" })}
        receiver={view.receiver}
      />
    );
  }

  if (view.kind === "cloud") {
    return (
      <CloudHomeScreen
        home={view.home}
        key={view.home.deviceId}
        onBack={() => setView({ kind: "list" })}
        onLeft={() => {
          setTick((t) => t + 1);
          setView(receivers.length || awayHomes(receivers).length ? { kind: "list" } : { kind: "add" });
        }}
      />
    );
  }

  return (
    <div className="sb-page">
      <div className="sb-head">
        <div className="hi">
          <h1>Jenix SmartCall</h1>
          <p className="sc-tagline">One touch for Nurse, Waiter, Peon</p>
        </div>
      </div>
      <div className="sb-card">
        {receivers.map((r) => (
          <button className="sb-row nc-rowbtn" key={r.deviceId} onClick={() => open(r)} type="button">
            <div className="swatch">
              <FiRadio size={16} />
            </div>
            <div className="body">
              <div className="t">{r.name}</div>
              <div className="s">{r.lanIp ?? r.host}</div>
            </div>
            <div className="r">
              <FiChevronRight color="var(--faint)" size={15} />
            </div>
          </button>
        ))}
        {away.map((h) => (
          <button className="sb-row nc-rowbtn" key={h.deviceId} onClick={() => setView({ kind: "cloud", home: h })} type="button">
            <div className="swatch">
              <FiCloud size={16} />
            </div>
            <div className="body">
              <div className="t">{h.name}</div>
              <div className="s">Alerts over the internet</div>
            </div>
            <div className="r">
              <FiChevronRight color="var(--faint)" size={15} />
            </div>
          </button>
        ))}
      </div>
      <button className="sb-btn primary" onClick={() => setView({ kind: "add" })} type="button">
        <FiPlus size={15} /> Add a receiver
      </button>
    </div>
  );
}
