import { useEffect, useState } from "react";

const QUERY = "(max-width: 1023px)";

/**
 * True on phones and tablets. Evaluated during the first render so children
 * mount with the right settings (canvas ratio, nav surface, logo) from the
 * start, then kept in sync if the viewport crosses the breakpoint.
 */
export function useCompact() {
  const [compact, setCompact] = useState(() =>
    typeof window !== "undefined" && window.matchMedia ? window.matchMedia(QUERY).matches : false
  );

  useEffect(() => {
    const mq = window.matchMedia(QUERY);
    const onChange = () => setCompact(mq.matches);
    onChange();
    mq.addEventListener("change", onChange);
    return () => mq.removeEventListener("change", onChange);
  }, []);

  return compact;
}

/**
 * Canvas ratio for the full-screen ASCII shader: native-ish on desktop (capped
 * so a retina display does not quadruple fill rate), 1x on compact devices.
 */
export function useAsciiDpr() {
  const compact = useCompact();
  const [desktopDpr] = useState(() => Math.min(window.devicePixelRatio || 1, 1.5));
  return compact ? 1 : desktopDpr;
}
