import { useState } from "react";
import { ArrowUpRight } from "lucide-react";
import CopyButton from "./CopyButton";
import { cn } from "../utils/cn";

const REPO = "https://github.com/Amogrotex/Nova-Lang";

const METHODS = [
  {
    id: "build",
    label: "Build",
    cmd: "git clone https://github.com/Amogrotex/Nova-Lang.git && cd Nova-Lang && make",
  },
  { id: "install", label: "Install", cmd: "sudo make install   # or: make install PREFIX=$HOME/.local" },
  { id: "run", label: "Run", cmd: "./nova examples/fizzbuzz.nv" },
  { id: "win", label: "Windows", cmd: "build-installer.bat   # experimental: MSYS2 + Inno Setup" },
];

const STEPS = [
  {
    n: "01",
    title: "Clone and build",
    body: "git clone, then make. Linux and macOS natively, Windows through WSL.",
  },
  {
    n: "02",
    title: "Run a program",
    body: "./nova examples/fizzbuzz.nv — or ./nova alone for the REPL, and -c for a one-liner.",
  },
  {
    n: "03",
    title: "Install it, optionally",
    body: "sudo make install puts nova and niv in /usr/local/bin. Uninstall with make uninstall.",
  },
];

const LINKS = [
  { label: "Language tour", href: "#examples" },
  { label: "Benchmarks", href: `${REPO}/blob/main/bench/RESULTS.md` },
  { label: "Roadmap", href: `${REPO}/blob/main/ROADMAP.md` },
  { label: "Security", href: `${REPO}/blob/main/SECURITY.md` },
];

export default function Install() {
  const [active, setActive] = useState(0);
  const method = METHODS[active];

  return (
    <section id="install" className="relative border-t border-white/10 bg-panel">
      <div className="mx-auto grid max-w-6xl gap-10 px-6 py-20 sm:gap-16 sm:py-28 lg:grid-cols-2 lg:gap-20">
        <div>
          <p className="font-mono text-sm text-orange-300">// getting started</p>
          <h2 className="mt-4 text-balance text-4xl font-semibold tracking-tight sm:text-5xl">
            A C11 compiler, make and Git. That&rsquo;s the list.
          </h2>

          <ol className="mt-10 space-y-6">
            {STEPS.map((s) => (
              <li key={s.n} className="flex gap-5">
                <span className="mt-0.5 font-mono text-sm text-zinc-500">{s.n}</span>
                <div>
                  <h3 className="font-medium text-zinc-50">{s.title}</h3>
                  <p className="mt-1 text-[15px] leading-relaxed text-zinc-400">{s.body}</p>
                </div>
              </li>
            ))}
          </ol>
        </div>

        <div className="min-w-0">
          <div className="overflow-hidden rounded-2xl border border-white/10 bg-ink shadow-2xl shadow-black/50">
            <div
              role="tablist"
              aria-label="Install method"
              className="thin-scroll flex overflow-x-auto border-b border-white/10"
            >
              {METHODS.map((m, i) => (
                <button
                  key={m.id}
                  role="tab"
                  aria-selected={i === active}
                  onClick={() => setActive(i)}
                  className={cn(
                    "relative whitespace-nowrap px-5 py-3.5 text-sm transition",
                    i === active ? "text-white" : "text-zinc-500 hover:text-zinc-200"
                  )}
                >
                  {m.label}
                  {i === active && (
                    <span className="absolute inset-x-3 bottom-0 h-0.5 rounded-full bg-gradient-to-r from-amber-200 to-orange-400" />
                  )}
                </button>
              ))}
            </div>

            <div className="p-5 sm:p-6">
              <div className="flex items-center justify-between gap-2 rounded-xl border border-white/10 bg-black/50 py-2 pl-4 pr-2">
                <code className="thin-scroll overflow-x-auto whitespace-nowrap font-mono text-[13px] text-zinc-100 sm:text-sm">
                  <span className="select-none text-orange-300">$ </span>
                  {method.cmd}
                </code>
                <CopyButton text={method.cmd} />
              </div>

              <p className="mt-5 text-sm text-zinc-400">Check that it works:</p>
              <div className="mt-2 rounded-xl border border-white/10 bg-black/50 px-4 py-3 font-mono text-[13px] leading-6 sm:text-sm">
                <div>
                  <span className="text-orange-300">$ </span>
                  <span className="text-zinc-100">./nova -c &apos;print(&quot;Hello, Nova!&quot;);&apos;</span>
                </div>
                <div className="text-zinc-300">Hello, Nova!</div>
              </div>
            </div>
          </div>

          <div className="mt-6 grid grid-cols-2 gap-3">
            {LINKS.map((l) => {
              const external = l.href.startsWith("http");
              return (
                <a
                  key={l.label}
                  href={l.href}
                  {...(external ? { target: "_blank", rel: "noreferrer" } : {})}
                  className="group flex items-center justify-between rounded-xl border border-white/10 bg-white/[0.02] px-4 py-3 text-sm text-zinc-300 transition hover:border-orange-300/40 hover:bg-white/5 hover:text-white"
                >
                  {l.label}
                  <ArrowUpRight
                    size={16}
                    className="text-zinc-500 transition group-hover:-translate-y-0.5 group-hover:translate-x-0.5 group-hover:text-orange-300"
                  />
                </a>
              );
            })}
          </div>
        </div>
      </div>
    </section>
  );
}
