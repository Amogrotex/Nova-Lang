import Logo, { GithubIcon } from "./Logo";

const REPO = "https://github.com/Amogrotex/Nova-Lang";

const COLUMNS = [
  {
    title: "Learn",
    links: [
      { label: "Language tour", href: "#examples" },
      { label: "README", href: `${REPO}#readme`, external: true },
      { label: "Roadmap", href: `${REPO}/blob/main/ROADMAP.md`, external: true },
      { label: "Changelog", href: `${REPO}/blob/main/CHANGELOG.md`, external: true },
    ],
  },
  {
    title: "Build",
    links: [
      { label: "make", href: "#tooling", external: false },
      { label: "make test", href: "#tooling", external: false },
      { label: "Benchmarks", href: `${REPO}/blob/main/bench/RESULTS.md`, external: true },
      { label: "selfhost/", href: `${REPO}/tree/main/selfhost`, external: true },
    ],
  },
  {
    title: "Project",
    links: [
      { label: "Contributing", href: `${REPO}/blob/main/CONTRIBUTING.md`, external: true },
      { label: "Security", href: `${REPO}/blob/main/SECURITY.md`, external: true },
      { label: "Issues", href: `${REPO}/issues`, external: true },
      { label: "MIT license", href: `${REPO}/blob/main/LICENSE`, external: true },
    ],
  },
];

export default function Footer() {
  return (
    <footer className="border-t border-white/10 bg-ink">
      <div className="mx-auto max-w-6xl px-6 py-16">
        <div className="grid gap-12 md:grid-cols-[1.4fr_repeat(3,1fr)]">
          <div>
            <a href="#top" className="inline-flex items-center gap-2.5" aria-label="Nova home">
              <Logo className="h-7 w-7" />
              <span className="font-mono text-lg font-medium tracking-tight">nova</span>
            </a>
            <p className="mt-4 max-w-xs text-sm leading-relaxed text-zinc-400">
              A small, bytecode-interpreted programming language built from scratch.
            </p>
            <a
              href={REPO}
              target="_blank"
              rel="noreferrer"
              className="mt-5 inline-flex items-center gap-2 rounded-lg border border-white/10 px-3 py-1.5 text-sm text-zinc-300 transition hover:border-white/25 hover:text-white"
            >
              <GithubIcon className="h-4 w-4" />
              Amogrotex/Nova-Lang
            </a>
          </div>

          {COLUMNS.map((c) => (
            <div key={c.title}>
              <h3 className="font-mono text-xs uppercase tracking-widest text-zinc-500">{c.title}</h3>
              <ul className="mt-4 space-y-3">
                {c.links.map((l) => (
                  <li key={l.label}>
                    <a
                      href={l.href}
                      {...(l.external ? { target: "_blank", rel: "noreferrer" } : {})}
                      className="inline-block py-1 text-sm text-zinc-300 transition hover:text-orange-300"
                    >
                      {l.label}
                    </a>
                  </li>
                ))}
              </ul>
            </div>
          ))}
        </div>

        <div className="mt-14 flex flex-col gap-3 border-t border-white/10 pt-6 text-sm text-zinc-500 sm:flex-row sm:items-center sm:justify-between">
          <p>© 2026 Amogrotex. Nova is released under the MIT license.</p>
          <p>
            ASCII background by{" "}
            <a
              href="https://reactbits.dev/backgrounds/gradient-ascii"
              target="_blank"
              rel="noreferrer"
              className="text-zinc-300 underline decoration-white/20 underline-offset-4 transition hover:text-orange-300"
            >
              React Bits
            </a>
          </p>
        </div>
      </div>
    </footer>
  );
}
