import { ArrowRight, BookOpen } from "lucide-react";
import AsciiBackdrop from "./AsciiBackdrop";
import LazyMount from "./LazyMount";
import { GithubIcon, MetallicMark } from "./Logo";

const REPO = "https://github.com/Amogrotex/Nova-Lang";

export default function FinalCta() {
  return (
    <section className="relative isolate overflow-hidden border-t border-white/10">
      <div
        className="absolute inset-0 -z-10 [mask-image:linear-gradient(to_bottom,transparent_0%,#000_18%,#000_82%,transparent_100%)]"
        aria-hidden="true"
      >
        <LazyMount
          className="h-full w-full"
          fallback={
            <div className="h-full w-full bg-[radial-gradient(60%_40%_at_50%_50%,rgba(251,146,60,0.22),transparent_70%)]" />
          }
        >
          <AsciiBackdrop shape="eclipse" scale={0.72} glow={0.45} cellSize={15} />
        </LazyMount>
      </div>

      <div className="relative mx-auto flex min-h-[840px] max-w-6xl flex-col items-center justify-between px-6 py-28 text-center md:min-h-[1000px]">
        <div>
          <h2
            className="mx-auto max-w-3xl text-balance text-4xl font-semibold tracking-tight sm:text-5xl md:text-6xl"
            style={{ textShadow: "0 2px 40px rgba(7,6,13,0.95)" }}
          >
            Read the compiler. Then change it.
          </h2>
        </div>

        <div className="pointer-events-none absolute left-1/2 top-1/2 h-24 w-24 -translate-x-1/2 -translate-y-1/2 md:h-28 md:w-28">
          <div className="absolute inset-[-45%] rounded-full bg-[radial-gradient(circle,rgba(251,146,60,0.32),transparent_65%)]" />
          <LazyMount className="relative h-full w-full">
            <MetallicMark className="h-full w-full" />
          </LazyMount>
        </div>

        <div>
          <p
            className="mx-auto max-w-xl text-lg leading-relaxed text-zinc-300"
            style={{ textShadow: "0 1px 24px rgba(7,6,13,0.95)" }}
          >
            Nova is built to be read: a lexer, parser, compiler and VM small enough to hold in your
            head — and then the same four pieces again, written in Nova.
          </p>
          <div className="mt-8 flex flex-col items-center justify-center gap-4 sm:flex-row">
            <a
              href={REPO}
              target="_blank"
              rel="noreferrer"
              className="inline-flex items-center gap-2 rounded-xl bg-gradient-to-r from-amber-200 to-orange-400 px-6 py-3 text-base font-medium text-ink shadow-[0_8px_40px_-8px] shadow-orange-400/60 transition hover:brightness-110"
            >
              <GithubIcon className="h-4 w-4" />
              Clone Nova
            </a>
            <a
              href={`${REPO}#readme`}
              target="_blank"
              rel="noreferrer"
              className="inline-flex items-center gap-2 rounded-xl border border-white/15 bg-black/40 px-6 py-3 text-base text-zinc-100 backdrop-blur transition hover:border-white/30 hover:bg-white/10"
            >
              <BookOpen size={18} className="text-fuchsia-300" />
              Read the README
              <ArrowRight size={16} className="text-orange-300" />
            </a>
          </div>
        </div>
      </div>
    </section>
  );
}
