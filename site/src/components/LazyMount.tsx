import { useEffect, useRef, useState, type ReactNode } from "react";

/**
 * Renders children only once its placeholder comes within `rootMargin` of the
 * viewport, so the WebGL setups (shader compilation, glyph atlas, Poisson
 * solve) stay off the critical path instead of all running at first paint.
 */
export default function LazyMount({
  children,
  fallback = null,
  rootMargin = "400px",
  className,
}: {
  children: ReactNode;
  fallback?: ReactNode;
  rootMargin?: string;
  className?: string;
}) {
  const ref = useRef<HTMLDivElement>(null);
  const [near, setNear] = useState(false);

  useEffect(() => {
    const el = ref.current;
    if (!el || near) return;
    if (!("IntersectionObserver" in window)) {
      setNear(true);
      return;
    }
    const io = new IntersectionObserver(
      (entries) => {
        if (entries.some((entry) => entry.isIntersecting)) {
          setNear(true);
          io.disconnect();
        }
      },
      { rootMargin }
    );
    io.observe(el);
    return () => io.disconnect();
  }, [rootMargin, near]);

  return (
    <div ref={ref} className={className}>
      {near ? children : fallback}
    </div>
  );
}
