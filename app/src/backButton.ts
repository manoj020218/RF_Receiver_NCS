import { App as CapacitorApp } from "@capacitor/app";
import { Capacitor } from "@capacitor/core";
import { useEffect, useRef } from "react";

/**
 * Android hardware/gesture Back. Screens register a handler while they have
 * something to close (an open sheet, a sub-screen, a non-default tab); the
 * most recently registered one runs. With nothing registered the app goes to
 * the background, like any Android app at its top screen.
 */
type Handler = () => void;
const stack: Array<{ id: number; run: () => Handler | undefined }> = [];
let nextId = 1;
let installed = false;

function install() {
  if (installed || !Capacitor.isNativePlatform()) return;
  installed = true;
  void CapacitorApp.addListener("backButton", () => {
    for (let i = stack.length - 1; i >= 0; i -= 1) {
      const handler = stack[i]!.run();
      if (handler) {
        handler();
        return;
      }
    }
    void CapacitorApp.minimizeApp();
  });
}

/** While `active`, Back calls `onBack` (latest registration wins). */
export function useBackHandler(active: boolean, onBack: Handler): void {
  const latest = useRef(onBack);
  latest.current = onBack;
  useEffect(() => {
    install();
    if (!active) return;
    const entry = { id: nextId++, run: () => latest.current };
    stack.push(entry);
    return () => {
      const index = stack.findIndex((item) => item.id === entry.id);
      if (index >= 0) stack.splice(index, 1);
    };
  }, [active]);
}
