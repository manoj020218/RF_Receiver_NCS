import type { ReactNode } from "react";
import { FiX } from "react-icons/fi";

import { useBackHandler } from "./backButton";

export function Sheet({ title, subtitle, onClose, children }: { title: string; subtitle?: string; onClose: () => void; children: ReactNode }) {
  useBackHandler(true, onClose);
  return (
    <>
      <button aria-label="Close" className="sheet-scrim" onClick={onClose} type="button" />
      <div className="sheet-panel" role="dialog">
        <div className="sheet-head">
          <div>
            <h2 style={{ fontSize: 17 }}>{title}</h2>
            {subtitle ? <p>{subtitle}</p> : null}
          </div>
          <button aria-label="Close" className="sb-iconbtn" onClick={onClose} type="button">
            <FiX size={16} />
          </button>
        </div>
        <div className="sheet-body">{children}</div>
      </div>
    </>
  );
}
