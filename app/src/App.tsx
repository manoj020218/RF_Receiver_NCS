import { useState } from "react";
import { FiChevronRight, FiPlus, FiRadio } from "react-icons/fi";

import { AddReceiverScreen } from "./AddReceiverScreen";
import { stopWatch } from "./backgroundAlerts";
import { useBackHandler } from "./backButton";
import { ReceiverScreen } from "./ReceiverScreen";
import { forgetReceiver, getLastReceiver, listReceivers, saveReceiver, setLastReceiver, type SavedReceiver } from "./saved";

type View = { kind: "list" } | { kind: "add" } | { kind: "receiver"; receiver: SavedReceiver };

function initialView(list: SavedReceiver[]): View {
  if (list.length === 0) return { kind: "add" };
  const last = list.find((r) => r.deviceId === getLastReceiver());
  if (last) return { kind: "receiver", receiver: last };
  return list.length === 1 ? { kind: "receiver", receiver: list[0]! } : { kind: "list" };
}

export function App() {
  const [receivers, setReceivers] = useState<SavedReceiver[]>(() => listReceivers());
  const [view, setView] = useState<View>(() => initialView(listReceivers()));

  const open = (receiver: SavedReceiver) => {
    setLastReceiver(receiver.deviceId);
    setView({ kind: "receiver", receiver });
  };

  useBackHandler(view.kind !== "list" && receivers.length > 0 && !(view.kind === "receiver" && receivers.length === 1), () =>
    setView({ kind: "list" })
  );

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
        onBack={receivers.length ? () => setView({ kind: "list" }) : undefined}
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
          setView(next.length ? { kind: "list" } : { kind: "add" });
        }}
        onSwitch={() => setView({ kind: "list" })}
        receiver={view.receiver}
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
      </div>
      <button className="sb-btn primary" onClick={() => setView({ kind: "add" })} type="button">
        <FiPlus size={15} /> Add a receiver
      </button>
    </div>
  );
}
