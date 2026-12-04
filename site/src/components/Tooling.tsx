import { useEffect, useState } from "react";
import { RotateCcw } from "lucide-react";
import AsciiBackdrop from "./AsciiBackdrop";
import LazyMount from "./LazyMount";
import { useInView } from "../hooks/useInView";
import { cn } from "../utils/cn";

type Line = { text: string; cmd?: boolean; tone?: "ok" | "dim"; pause?: number };

const SESSION: Line[] = [
  { cmd: true, text: "git clone https://github.com/Amogrotex/Nova-Lang.git" },
  { text: "Cloning into 'Nova-Lang'...", tone: "dim" },
  { cmd: true, text: "cd Nova-Lang && make" },
  { text: "✓ built ./nova and niv", tone: "ok" },
  { cmd: true, text: "./nova -c 'print(\"Hello, Nova!\");'" },
  { text: "Hello, Nova!" },
  { cmd: true, text: "make test" },
  { text: "✓ examples passed", tone: "ok" },
  { cmd: true, text: "./tests/run_tests.sh --quick" },
  { text: "✓ bytecode, behaviour and diagnostics match", tone: "ok", pause: 320 },
];

const TOOLS = [
  {
    cmd: "make",
    body: "Builds the C compiler, the VM and the niv command. GCC or Clang, C11, POSIX shell.",
  },
  {
    cmd: "./nova",
    body: "No arguments opens the REPL; -c runs a one-liner; args() reads what follows the file.",
  },
  {
    cmd: "make test",
    body: "Runs the examples. tests/run_tests.sh adds differential and stage-2 bootstrap checks.",
  },
  {
    cmd: "./bench/run_bench.sh",
    body: "Nova against Python, with --selfhost for the Nova-in-Nova numbers. Results in bench/.",
  },
];

const sleep = (ms: number) => new Promise<void>((r) => setTimeout(r, ms));

export default function Tooling() {
  const [ref, inView] = useInView<HTMLDivElement>(0.35);
  const [run, setRun] = useState(0);
  const [view, setView] = useState({ line: -1, chars: 0 });
  const [done, setDone] = useState(false);

  useEffect(() => {
    if (!inView) return;
    const reduce = window.matchMedia?.("(prefers-reduced-motion: reduce)").matches;
    if (reduce) {
      setView({ line: SESSION.length - 1, chars: 999 });
      setDone(true);
      return;
    }
    let cancelled = false;
    setDone(false);
    setView({ line: -1, chars: 0 });

    (async () => {
      await sleep(250);
      for (let i = 0; i < SESSION.length; i++) {
        const l = SESSION[i];
        if (l.cmd) {
          for (let c = 1; c <= l.text.length; c++) {
            if (cancelled) return;
            setView({ line: i, chars: c });
            await sleep(20);
          }
          await sleep(260);
        } else {
          if (cancelled) return;
          setView({ line: i, chars: l.text.length });
          await sleep(l.pause ?? 170);
        }
      }
      if (!cancelled) setDone(true);
    })();

    return () => {
      cancelled = true;
    };
  }, [inView, run]);

  const visible = SESSION.slice(0, view.line + 1);

  return (
    <section id="tooling" className="relative isolate overflow-hidden border-t border-white/10">
      <div
        className="absolute inset-0 -z-10 [mask-image:linear-gradient(to_bottom,transparent_0%,#000_22%,#000_78%,transparent_100%)]"
        aria-hidden="true"
      >
        <LazyMount
          className="h-full w-full"
          fallback={
            <div className="h-full w-full bg-[radial-gradient(120%_70%_at_50%_50%,rgba(139,60,245,0.3),transparent_70%)]" />
          }
        >
          <AsciiBackdrop shape="pinch" scale={1.1} glow={0.4} cellSize={15} />
        </LazyMount>
      </div>

      <div className="mx-auto max-w-6xl px-6 py-20 sm:py-28">
        <div className="mx-auto max-w-2xl text-center">
          <p className="font-mono text-sm text-orange-300">// one repo</p>
          <h2
            className="mt-4 text-balance text-4xl font-semibold tracking-tight sm:text-5xl"
            style={{ textShadow: "0 2px 30px rgba(7,6,13,0.9)" }}
          >
            Clone it, run make, done.
          </h2>
          <p
            className="mt-5 text-lg leading-relaxed text-zinc-300"
            style={{ textShadow: "0 1px 20px rgba(7,6,13,0.9)" }}
          >
            One C codebase and a Nova self-host. The only requirements are a C11 compiler,{" "}
            <code className="rounded bg-white/10 px-1.5 py-0.5 font-mono text-[0.9em] text-amber-200">
              make
            </code>
            , Git and a POSIX shell — tests and benchmarks come with the checkout.
          </p>
        </div>

        <div ref={ref} className="mx-auto mt-14 max-w-3xl">
          <div className="overflow-hidden rounded-2xl border border-white/15 bg-[#0a0812]/80 shadow-2xl shadow-black/60 backdrop-blur-xl">
            <div className="flex items-center justify-between border-b border-white/10 px-4 py-3">
              <div className="flex items-center gap-2">
                <span className="h-3 w-3 rounded-full bg-rose-400/80" />
                <span className="h-3 w-3 rounded-full bg-amber-300/80" />
                <span className="h-3 w-3 rounded-full bg-emerald-400/80" />
                <span className="ml-3 font-mono text-xs text-zinc-400">~/Nova-Lang</span>
              </div>
              <button
                type="button"
                onClick={() => setRun((n) => n + 1)}
                aria-label="Replay terminal session"
                className="inline-flex items-center gap-1.5 rounded-md px-2 py-1 text-xs text-zinc-400 transition hover:bg-white/10 hover:text-white"
              >
                <RotateCcw size={13} />
                Replay
              </button>
            </div>

            <div className="thin-scroll h-[24rem] overflow-x-auto px-4 py-4 font-mono text-[12px] leading-5 sm:h-[25.5rem] sm:px-5 sm:text-sm sm:leading-6">
              {visible.map((l, i) => {
                const isLast = i === view.line;
                const text = l.cmd && isLast ? l.text.slice(0, view.chars) : l.text;
                return (
                  <div
                    key={i}
                    className={cn(
                      "whitespace-pre",
                      l.cmd && "mt-1 first:mt-0",
                      l.tone === "ok" && "text-emerald-300",
                      l.tone === "dim" && "text-zinc-500",
                      !l.tone && !l.cmd && "text-zinc-200"
                    )}
                  >
                    {l.cmd && <span className="text-orange-300">$ </span>}
                    <span className={l.cmd ? "text-zinc-100" : undefined}>{text}</span>
                    {isLast && !done && l.cmd && (
                      <span className="animate-blink ml-px inline-block h-4 w-2 translate-y-0.5 bg-orange-300" />
                    )}
                  </div>
                );
              })}
              {(done || view.line === -1) && (
                <div className="mt-1 whitespace-pre">
                  <span className="text-orange-300">$ </span>
                  <span className="animate-blink inline-block h-4 w-2 translate-y-0.5 bg-orange-300" />
                </div>
              )}
            </div>
          </div>
        </div>

        <div className="mx-auto mt-10 grid max-w-5xl gap-4 sm:grid-cols-2 lg:grid-cols-4">
          {TOOLS.map((t) => (
            <div
              key={t.cmd}
              className="rounded-xl border border-white/10 bg-black/40 p-5 backdrop-blur transition hover:border-orange-300/40"
            >
              <code className="font-mono text-sm text-amber-200">{t.cmd}</code>
              <p className="mt-2 text-sm leading-relaxed text-zinc-400">{t.body}</p>
            </div>
          ))}
        </div>
      </div>
    </section>
  );
}
