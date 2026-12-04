import { useCallback, useEffect, useRef, useState } from "react";
import { Loader, Play } from "lucide-react";
import Code from "./Code";
import { SAMPLES, type OutLine } from "../data/samples";
import { cn } from "../utils/cn";

const TONE: Record<NonNullable<OutLine["tone"]>, string> = {
  dim: "text-zinc-500",
  ok: "text-emerald-300",
  err: "text-rose-400",
  warn: "text-amber-300",
  hint: "text-sky-300",
};

export default function Showcase() {
  const [active, setActive] = useState(0);
  const [running, setRunning] = useState(true);
  const timer = useRef<number | undefined>(undefined);
  const sample = SAMPLES[active];

  const run = useCallback(() => {
    window.clearTimeout(timer.current);
    setRunning(true);
    timer.current = window.setTimeout(() => setRunning(false), 520);
  }, []);

  useEffect(() => {
    run();
    return () => window.clearTimeout(timer.current);
  }, [active, run]);

  return (
    <section id="examples" className="relative border-t border-white/10 bg-panel">
      <div className="mx-auto max-w-6xl px-6 py-20 sm:py-28">
        <div className="max-w-2xl">
          <p className="font-mono text-sm text-orange-300">// examples/</p>
          <h2 className="mt-4 text-balance text-4xl font-semibold tracking-tight sm:text-5xl">
            Four programs, straight from the repo.
          </h2>
          <p className="mt-5 text-lg leading-relaxed text-zinc-400">
            Every snippet below is real Nova — the same code you&rsquo;ll find in{" "}
            <code className="rounded bg-white/10 px-1.5 py-0.5 font-mono text-[0.9em] text-amber-200">
              examples/
            </code>{" "}
            and the language tour in the README. Pick one and hit run.
          </p>
        </div>

        <div className="mt-14 grid gap-8 lg:grid-cols-[340px_minmax(0,1fr)]">
          {/* Tabs */}
          <div role="tablist" aria-label="Code examples" className="flex flex-col gap-2">
            {SAMPLES.map((s, i) => {
              const isActive = i === active;
              return (
                <button
                  key={s.id}
                  role="tab"
                  aria-selected={isActive}
                  onClick={() => setActive(i)}
                  className={cn(
                    "group rounded-xl border p-4 text-left transition",
                    isActive
                      ? "border-orange-300/40 bg-gradient-to-br from-orange-400/10 to-fuchsia-500/10"
                      : "border-white/10 bg-white/[0.02] hover:border-white/20 hover:bg-white/5"
                  )}
                >
                  <div className="flex items-center gap-3">
                    <span
                      className={cn(
                        "font-mono text-xs",
                        isActive ? "text-orange-300" : "text-zinc-500"
                      )}
                    >
                      0{i + 1}
                    </span>
                    <span
                      className={cn(
                        "text-base font-medium",
                        isActive ? "text-white" : "text-zinc-300"
                      )}
                    >
                      {s.title}
                    </span>
                  </div>
                  <div
                    className={cn(
                      "grid transition-all duration-300",
                      isActive ? "mt-2 grid-rows-[1fr] opacity-100" : "grid-rows-[0fr] opacity-0"
                    )}
                  >
                    <p className="overflow-hidden pl-8 text-sm leading-relaxed text-zinc-400">
                      {s.blurb}
                    </p>
                  </div>
                </button>
              );
            })}
          </div>

          {/* Editor + terminal */}
          <div className="min-w-0 overflow-hidden rounded-2xl border border-white/10 bg-ink shadow-2xl shadow-black/50">
            <div className="flex items-center justify-between border-b border-white/10 px-4 py-2.5">
              <div className="flex items-center gap-2">
                <span className="h-3 w-3 rounded-full bg-rose-400/80" />
                <span className="h-3 w-3 rounded-full bg-amber-300/80" />
                <span className="h-3 w-3 rounded-full bg-emerald-400/80" />
                <span className="ml-3 font-mono text-xs text-zinc-400">{sample.file}</span>
              </div>
              <button
                type="button"
                onClick={run}
                disabled={running}
                className="inline-flex items-center gap-1.5 rounded-md bg-white/10 px-3 py-1.5 text-xs font-medium text-zinc-100 transition hover:bg-white/15 disabled:opacity-60"
              >
                {running ? (
                  <Loader size={13} className="animate-spin" />
                ) : (
                  <Play size={13} className="fill-current" />
                )}
                {running ? "Building" : "Run"}
              </button>
            </div>

            <Code key={sample.id} code={sample.code} errorLines={sample.errorLines} className="py-4" />

            <div className="min-h-[11.5rem] border-t border-white/10 bg-black/40 px-4 py-4 font-mono text-[13px] leading-6 sm:text-sm">
              <div>
                <span className="text-orange-300">$ </span>
                <span className="text-zinc-200">vsp run {sample.file}</span>
              </div>

              {running ? (
                <div className="mt-1 text-zinc-500">
                  compiling<span className="animate-blink">…</span>
                </div>
              ) : (
                <div className="mt-1">
                  <div className="thin-scroll overflow-x-auto">
                    {sample.output.map((l, i) => (
                      <div
                        key={i}
                        className={cn("whitespace-pre", l.tone ? TONE[l.tone] : "text-zinc-100")}
                      >
                        {l.text}
                      </div>
                    ))}
                  </div>
                  <div className={cn("mt-2", sample.ok ? "text-emerald-300" : "text-rose-400")}>
                    {sample.ok ? "✓ exited 0" : "✗ exited 1"}
                  </div>
                </div>
              )}
            </div>
          </div>
        </div>
      </div>
    </section>
  );
}
