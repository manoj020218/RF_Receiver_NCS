import { FiBriefcase, FiCoffee, FiHeart, FiHome, FiUsers } from "react-icons/fi";

import { MODE_ORDER, MODES, type ServiceMode } from "./modes";

const ICONS: Record<ServiceMode, JSX.Element> = {
  hospital: <FiHeart size={18} />,
  hotel: <FiHome size={18} />,
  restaurant: <FiCoffee size={18} />,
  office: <FiBriefcase size={18} />,
  home: <FiUsers size={18} />
};

/** The SmartCall modes as large choices. */
export function ModePicker({ value, disabled, onPick }: { value: ServiceMode; disabled?: boolean; onPick: (m: ServiceMode) => void }) {
  return (
    <div className="sc-modes">
      {MODE_ORDER.map((m) => (
        <button className={`sc-mode ${value === m ? "on" : ""}`} disabled={disabled} key={m} onClick={() => onPick(m)} type="button">
          <span className="sc-mode-icon">{ICONS[m]}</span>
          <span className="sc-mode-text">
            <b>{MODES[m].label} mode</b>
            <small>{MODES[m].blurb}</small>
          </span>
        </button>
      ))}
    </div>
  );
}
