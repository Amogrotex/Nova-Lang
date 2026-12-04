import { Braces, Cpu, GitBranch, Package, RotateCcw, Zap } from "lucide-react";

const FEATURES = [
  {
    icon: Cpu,
    title: "Handwritten toolchain",
    body: "A lexer, parser, bytecode compiler and stack-based VM, all written by hand in C11. No parser generator, no dependencies beyond make.",
  },
  {
    icon: GitBranch,
    title: "It compiles itself",
    body: "selfhost/ holds a lexer, compiler, bytecode dumper and VM written in Nova. Stage 1 and stage 2 bytecode listings match the C compiler.",
  },
  {
    icon: RotateCcw,
    title: "A precise collector",
    body: "Mark-and-sweep that runs at safe points in the interpreter loop. Call gc() and gc_stats() yourself, or reach for --gc-stress and --gc-off.",
  },
  {
    icon: Braces,
    title: "A real little language",
    body: "Functions, recursion, arrays, dictionaries, string slicing, imports and try/catch — with C-style for loops and a REPL when you run ./nova alone.",
  },
  {
    icon: Package,
    title: "niv, a Git package manager",
    body: "niv install owner/repository straight into ./nova_pkg/, from GitHub or any https, ssh, git or file URL. No registry, no lockfile — yet.",
  },
  {
    icon: Zap,
    title: "Tested against itself",
    body: "The differential suite compares bytecode, behaviour and diagnostics between both implementations; bench/ records Nova against Python.",
  },
];

export default function Features() {
  return (
    <section id="features" className="relative mx-auto max-w-6xl px-6 py-20 sm:py-28">
      <div className="max-w-2xl">
        <p className="font-mono text-sm text-orange-300">// at a glance</p>
        <h2 className="mt-4 text-balance text-4xl font-semibold tracking-tight sm:text-5xl">
          Everything here was written by hand.
        </h2>
        <p className="mt-5 text-lg leading-relaxed text-zinc-400">
          Nova is an experimental project about learning, bootstrapping and language design — so the
          whole pipeline is small enough to read in an afternoon.
        </p>
      </div>

      <div className="mt-14 grid gap-px overflow-hidden rounded-2xl border border-white/10 bg-white/10 sm:grid-cols-2 lg:grid-cols-3">
        {FEATURES.map(({ icon: Icon, title, body }) => (
          <article
            key={title}
            className="group relative bg-ink p-8 transition-colors duration-300 hover:bg-panel"
          >
            <div className="pointer-events-none absolute inset-0 opacity-0 transition-opacity duration-500 group-hover:opacity-100 [background:radial-gradient(400px_circle_at_50%_0%,rgba(251,146,60,0.12),transparent_70%)]" />
            <div className="relative">
              <div className="flex h-11 w-11 items-center justify-center rounded-xl border border-white/10 bg-white/5 text-orange-300 transition group-hover:border-orange-300/40 group-hover:text-amber-200">
                <Icon size={22} strokeWidth={1.75} />
              </div>
              <h3 className="mt-6 text-lg font-medium text-zinc-50">{title}</h3>
              <p className="mt-2 text-[15px] leading-relaxed text-zinc-400">{body}</p>
            </div>
          </article>
        ))}
      </div>
    </section>
  );
}
