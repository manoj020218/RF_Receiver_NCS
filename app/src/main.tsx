import { StrictMode } from "react";
import { createRoot } from "react-dom/client";

import { App } from "./App";
import "./styles.css";
import "./base.css";
import "./theme/premium.css";
import "./nurse.css";
import { syncCloud } from "./cloud";
import { installTouchFeedback } from "./feedback";
import { UpdateBanner } from "./UpdateBanner";

installTouchFeedback();
void syncCloud();

createRoot(document.getElementById("root")!).render(
  <StrictMode>
    <UpdateBanner />
    <App />
  </StrictMode>
);
