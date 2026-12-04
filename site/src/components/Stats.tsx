const STATS = [
  { value: "v0.2.0", label: "experimental — APIs and bytecode may change" },
  { value: "MIT", label: "licensed, source on GitHub" },
  { value: "C11", label: "handwritten lexer, parser, compiler and VM" },
  { value: "2", label: "compilers: the C toolchain and its Nova self-host" },
];

export default function Stats() {
  return (
    <section aria-label="Nova at a glance" className="relative border-y border-white/10 bg-panel">
      <div className="mx-auto grid max-w-6xl grid-cols-2 gap-px bg-white/10 md:grid-cols-4">
        {STATS.map((s) => (
          <div key={s.label} className="bg-panel px-6 py-10 text-center md:text-left">
            <div className="bg-gradient-to-br from-amber-100 via-orange-300 to-fuchsia-400 bg-clip-text font-mono text-3xl font-medium tracking-tight text-transparent sm:text-4xl">
              {s.value}
            </div>
            <div className="mt-2 text-sm leading-snug text-zinc-400">{s.label}</div>
          </div>
        ))}
      </div>
    </section>
  );
}
