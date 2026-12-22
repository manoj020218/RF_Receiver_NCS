import { useState } from "react";
import { FiDownload, FiX } from "react-icons/fi";

import { startUpdate, useAppUpdate } from "./appUpdate";

/** Small banner at the top while a newer app version is on Google Play. "Later" hides it until the next start. */
export function UpdateBanner() {
  const update = useAppUpdate();
  const [hiddenFor, setHiddenFor] = useState<number | undefined>(undefined);
  if (!update.available || hiddenFor === update.versionCode) return null;
  return (
    <div className="td-update" role="status">
      <span className="td-update-dot" aria-hidden="true" />
      <div className="td-update-text">
        <b>App update available</b>
        <span>A new version is ready on Google Play.</span>
      </div>
      <button className="td-update-go" onClick={startUpdate} type="button">
        <FiDownload size={14} /> Update
      </button>
      <button aria-label="Later" className="td-update-x" onClick={() => setHiddenFor(update.versionCode)} type="button">
        <FiX size={16} />
      </button>
    </div>
  );
}
