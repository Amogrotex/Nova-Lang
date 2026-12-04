import { ArrowRight, BookOpen } from "lucide-react";
import AsciiBackdrop from "./AsciiBackdrop";
import Code from "./Code";
import CopyButton from "./CopyButton";

const CLONE = "git clone https://github.com/Amogrotex/Nova-Lang.git";

const GREET = `fn greet(name) {
    return "Hello, " + name + "!";
}

print(greet("world"));`;

export default function Hero() {
  return (
    <section id="top" className="relative isolate overflow-hidden">
      {/* React Bits — Gradient ASCII background */}
      <div
        className="absolute inset-0 -z-10 [mask-image:linear-gradient(to_bottom,#000_0%,#000_94%,transparent_100%)]"
        aria-hidden="true"
      >
        <AsciiBackdrop
          shape="rise"
          scale={1.45}
          softness={0.95}
          glow={0.55}
          gradientOpacity={0.8}
          glyphOpacity={1}
        />
      </div>

      <div className="mx-auto max-w-6xl px-6 pb-24 pt-28 text-center sm:pb-32 sm:pt-40">
        <a
          href="https://github.com/Amogrotex/Nova-Lang/blob/main/ROADMAP.md"
          target="_blank"
          rel="noreferrer"
          className="animate-rise inline-flex items-center gap-2 rounded-full border border-white/15 bg-black/30 py-1.5 pl-2 pr-4 text-sm text-zinc-200 backdrop-blur transition hover:border-orange-300/50"
        >
          <span className="rounded-full bg-gradient-to-r from-amber-200 to-orange-400 px-2 py-0.5 font-mono text-[11px] font-medium text-ink">
            v0.2.0
          </span>
          <span>
            Experimental<span className="hidden sm:inline"> — APIs and bytecode may change</span>
          </span>
          <ArrowRight size={14} className="text-orange-300" />
        </a>

        <h1
          className="animate-rise mx-auto mt-8 max-w-4xl text-balance text-5xl font-semibold leading-[1.04] tracking-tight [animation-delay:90ms] sm:text-6xl md:text-7xl"
          style={{ textShadow: "0 2px 40px rgba(7,6,13,0.8)" }}
        >
          A small language,{" "}
          <span className="bg-gradient-to-r from-amber-200 via-orange-300 to-fuchsia-400 bg-clip-text text-transparent">
            built from scratch.
          </span>
        </h1>

        <p
          className="animate-rise mx-auto mt-6 max-w-2xl text-pretty text-lg leading-relaxed text-zinc-300 [animation-delay:180ms] sm:text-xl"
          style={{ textShadow: "0 1px 24px rgba(7,6,13,0.9)" }}
        >
          Nova is a bytecode-interpreted language with a handwritten lexer, parser, compiler and
          stack-based VM in C — plus a Nova implementation of its own toolchain, and{" "}
          <code className="rounded bg-white/10 px-1.5 py-0.5 font-mono text-[0.9em] text-amber-200">
            niv
          </code>
          , a Git-based package manager.
        </p>

        <div className="animate-rise mt-10 flex flex-col items-center justify-center gap-4 [animation-delay:270ms] sm:flex-row">
          <a
            href="#install"
            className="inline-flex items-center gap-2 rounded-xl bg-gradient-to-r from-amber-200 to-orange-400 px-6 py-3 text-base font-medium text-ink shadow-[0_8px_40px_-8px] shadow-orange-400/60 transition hover:brightness-110"
          >
            Get started
            <ArrowRight size={18} />
          </a>
          <a
            href="#examples"
            className="inline-flex items-center gap-2 rounded-xl border border-white/15 bg-black/30 px-6 py-3 text-base text-zinc-100 backdrop-blur transition hover:border-white/30 hover:bg-white/10"
          >
            <BookOpen size={18} className="text-fuchsia-300" />
            See it in action
          </a>
        </div>

        <div className="animate-rise mx-auto mt-6 flex max-w-full items-center justify-between gap-2 rounded-xl border border-white/10 bg-black/40 py-1.5 pl-4 pr-1.5 backdrop-blur [animation-delay:340ms] sm:w-fit">
          <code className="thin-scroll overflow-x-auto whitespace-nowrap font-mono text-[13px] text-zinc-300 sm:text-sm">
            <span className="select-none text-orange-300">$ </span>
            {CLONE}
          </code>
          <CopyButton text={CLONE} />
        </div>

        {/* Glass editor window sitting in the glow */}
        <div className="animate-rise mx-auto mt-14 max-w-2xl text-left [animation-delay:450ms] sm:mt-20">
          <div className="overflow-hidden rounded-2xl border border-white/15 bg-[#0a0812]/70 shadow-2xl shadow-black/60 backdrop-blur-xl">
            <div className="flex items-center gap-2 border-b border-white/10 px-4 py-3">
              <span className="h-3 w-3 rounded-full bg-rose-400/80" />
              <span className="h-3 w-3 rounded-full bg-amber-300/80" />
              <span className="h-3 w-3 rounded-full bg-emerald-400/80" />
              <span className="ml-3 font-mono text-xs text-zinc-400">greet.nv</span>
            </div>
            <Code code={GREET} lineNumbers={false} className="py-4" />
            <div className="border-t border-white/10 bg-black/30 px-4 py-3 font-mono text-[13px] leading-6 sm:text-sm">
              <div>
                <span className="text-orange-300">$ </span>
                <span className="text-zinc-200">./nova greet.nv</span>
              </div>
              <div className="text-zinc-100">
                Hello, world!
                <span className="animate-blink ml-1 inline-block h-4 w-2 translate-y-0.5 bg-orange-300" />
              </div>
            </div>
          </div>
        </div>
      </div>
    </section>
  );
}
