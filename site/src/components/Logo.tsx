import { useEffect, useState, useId } from "react";
import MetallicPaint from "./MetallicPaint";

/** The Nova mark: a planet with a ring — the 🪐 in the repo's own README. */
const MARK_PATHS = `
  <circle cx="16" cy="16" r="7" fill="#ffffff"/>
  <ellipse cx="16" cy="16" rx="14.5" ry="5.5" transform="rotate(-22 16 16)" fill="none" stroke="#ffffff" stroke-width="2.2"/>
`;

/**
 * The mark as a white silhouette on a transparent field — MetallicPaint reads
 * only the alpha channel (see readMask), so colour here is irrelevant.
 */
export const NOVA_MARK_SRC =
  "data:image/svg+xml," +
  encodeURIComponent(
    `<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" viewBox="0 0 32 32">${MARK_PATHS}</svg>`
  );

// MetallicPaint keeps vector sources at 2048px but caps rasters at 1024px. The
// depth field is solved at 512 either way, so pre-rasterising the mark here
// cuts each instance's pixel work roughly 4x with an identical result.
const MARK_SIZE = 1024;

// Shared across every MetallicMark on the page: one raster, one PNG encode.
let markRaster: string | null = null;
let markJob: Promise<string> | null = null;

function rasterizeMark(): Promise<string> {
  if (markRaster) return Promise.resolve(markRaster);
  if (markJob) return markJob;

  markJob = new Promise<string>((resolve, reject) => {
    const image = new Image();
    image.onload = () => {
      const canvas = document.createElement("canvas");
      canvas.width = MARK_SIZE;
      canvas.height = MARK_SIZE;
      const context = canvas.getContext("2d");
      if (!context) return reject(new Error("2d context unavailable"));
      context.drawImage(image, 0, 0, MARK_SIZE, MARK_SIZE);
      markRaster = canvas.toDataURL("image/png");
      resolve(markRaster);
    };
    image.onerror = () => reject(new Error("mark failed to load"));
    image.src = NOVA_MARK_SRC;
  }).catch(() => {
    markJob = null;
    return NOVA_MARK_SRC;
  });

  return markJob;
}

/** Resolves to the shared 1024px mark raster, kicking the work off at first call. */
function useMarkRaster(): string | undefined {
  const [src, setSrc] = useState<string | undefined>(markRaster ?? undefined);

  useEffect(() => {
    let alive = true;
    rasterizeMark().then((url) => {
      if (alive) setSrc(url);
    });
    return () => {
      alive = false;
    };
  }, []);

  return src;
}

export function GithubIcon({ className }: { className?: string }) {
  return (
    <svg viewBox="0 0 24 24" className={className} fill="currentColor" aria-hidden="true">
      <path d="M12 .5C5.65.5.5 5.65.5 12c0 5.08 3.29 9.39 7.86 10.91.58.1.79-.25.79-.56v-2c-3.2.7-3.87-1.37-3.87-1.37-.52-1.33-1.28-1.69-1.28-1.69-1.04-.71.08-.7.08-.7 1.15.08 1.76 1.18 1.76 1.18 1.03 1.76 2.7 1.25 3.36.96.1-.75.4-1.25.73-1.54-2.55-.29-5.24-1.28-5.24-5.68 0-1.26.45-2.28 1.18-3.08-.12-.29-.51-1.46.11-3.05 0 0 .97-.31 3.17 1.18a11 11 0 0 1 5.77 0c2.2-1.49 3.17-1.18 3.17-1.18.62 1.59.23 2.76.11 3.05.74.8 1.18 1.82 1.18 3.08 0 4.41-2.69 5.38-5.25 5.67.41.36.78 1.06.78 2.14v3.17c0 .31.21.67.8.56A11.51 11.51 0 0 0 23.5 12C23.5 5.65 18.35.5 12 .5Z" />
    </svg>
  );
}

export default function Logo({ className }: { className?: string }) {
  const id = useId();
  return (
    <svg viewBox="0 0 32 32" className={className} fill="none" aria-hidden="true">
      <defs>
        <linearGradient id={id} x1="4" y1="4" x2="28" y2="28" gradientUnits="userSpaceOnUse">
          <stop stopColor="#fde68a" />
          <stop offset="0.5" stopColor="#fb923c" />
          <stop offset="1" stopColor="#e879f9" />
        </linearGradient>
      </defs>
      <circle cx="16" cy="16" r="7" fill={`url(#${id})`} />
      <ellipse
        cx="16"
        cy="16"
        rx="14.5"
        ry="5.5"
        transform="rotate(-22 16 16)"
        fill="none"
        stroke={`url(#${id})`}
        strokeWidth="2.2"
      />
    </svg>
  );
}

/**
 * The mark rendered with React Bits' MetallicPaint (prism preset, orange #f97316).
 * Fills its parent, so the caller owns the size.
 */
export function MetallicMark({
  className,
  scale = 0.6,
  density = 6,
}: {
  className?: string;
  scale?: number;
  density?: number;
}) {
  return (
    <div className={`h-full w-full ${className ?? ""}`.trim()} aria-hidden="true">
      <MetallicPaint
        imageSrc={useMarkRaster()}
        color="#f97316"
        density={density}
        softness={0.8}
        dispersion={1}
        distortion={0.4}
        edgeBend={0.4}
        angle={0}
        scale={scale}
        speed={1}
        mouseTilt={0.5}
        dpr={2}
      />
    </div>
  );
}
