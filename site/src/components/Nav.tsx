import { useEffect, type CSSProperties } from "react";
import CardNav, { type CardNavItem } from "./CardNav";
import { MetallicMark } from "./Logo";
import { useCompact } from "../hooks/useCompact";

// Card tints run left-to-right through the dusk palette so the row reads as one surface.
const CARDS: CardNavItem[] = [
  {
    label: "Features",
    description: "What the toolchain actually does.",
    bgColor: "#241a3d",
    textColor: "#f5f3fa",
    links: [
      { label: "Handwritten in C", href: "#features" },
      { label: "Self-hosting", href: "#features" },
      { label: "Garbage collector", href: "#features" },
      { label: "niv packages", href: "#features" },
    ],
  },
  {
    label: "Examples",
    description: "Real programs from examples/.",
    bgColor: "#281a3b",
    textColor: "#f5f3fa",
    links: [
      { label: "tour.nv", href: "#examples" },
      { label: "fib.nv", href: "#examples" },
      { label: "try_catch.nv", href: "#examples" },
      { label: "gc.nv", href: "#examples" },
    ],
  },
  {
    label: "Build",
    description: "make, test and bench, no deps.",
    bgColor: "#2d1a37",
    textColor: "#f5f3fa",
    links: [
      { label: "make", href: "#tooling" },
      { label: "make test", href: "#tooling" },
      { label: "run_tests.sh", href: "#tooling" },
      { label: "run_bench.sh", href: "#tooling" },
    ],
  },
  {
    label: "Install",
    description: "C11, make and Git. POSIX shell.",
    bgColor: "#331d31",
    textColor: "#f5f3fa",
    links: [
      { label: "Build from source", href: "#install" },
      { label: "make install", href: "#install" },
      { label: "Windows (experimental)", href: "#install" },
      { label: "Requirements", href: "#install" },
    ],
  },
];

export default function Nav() {
  const compact = useCompact();

  // The card menu overlays the page on touch layouts, so hold the page still
  // while it is open. It closes on link tap, outside tap or Escape.
  useEffect(() => () => void (document.body.style.overflow = ""), []);
  const lockScroll = (open: boolean) => {
    document.body.style.overflow = open ? "hidden" : "";
  };

  return (
    <header
      className="pointer-events-none fixed inset-x-0 top-0 z-50 px-4 pt-4"
      style={{ paddingTop: "calc(1rem + env(safe-area-inset-top, 0px))" }}
    >
      <CardNav
        className="pointer-events-auto"
        logo={
          <span className="flex h-10 items-center gap-2.5">
            <span className="relative block h-10 w-10 shrink-0">
              <span className="absolute inset-[-25%] rounded-full bg-[radial-gradient(circle,rgba(251,146,60,0.3),transparent_65%)]" />
              <span className="relative block h-full w-full">
                <MetallicMark scale={1} density={2} />
              </span>
            </span>
            <span className="font-mono text-[16px] font-medium tracking-tight">nova</span>
          </span>
        }
        logoAlt="Nova — back to top"
        logoHref="#top"
        items={CARDS}
        cta={{ label: "Get started", href: "#install" }}
        theme="dark"
        surface={compact ? "solid" : "glass"}
        onOpenChange={lockScroll}
        openOn="click"
        cardEffect="rise"
        maxWidth={1040}
        accentColor="linear-gradient(90deg, #fde68a 0%, #fb923c 100%)"
        style={{ "--cn-cta-ink": "#121016", "--cn-logo": "40px" } as CSSProperties}
        ariaLabel="Main"
      />
    </header>
  );
}
