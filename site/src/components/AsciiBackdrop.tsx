import GradientASCII, { type GradientASCIIProps } from "./GradientASCII";
import { useAsciiDpr } from "../hooks/useCompact";

// Code-flavoured glyph ramp: sparse punctuation at the edges, dense glyphs in the hot core.
const CODE_GLYPHS = " .:;/<>(){}=+*01#@";
const FONT = '"Geist Mono", ui-monospace, SFMono-Regular, Menlo, Consolas, monospace';

// Dusk palette — deep violet -> orchid -> ember -> warm cream
export const DUSK = ["#3b1394", "#8b3cf5", "#e45cf2", "#ff8a3d", "#ffe9bd"];

/**
 * Thin wrapper around the React Bits <GradientASCII /> background that bakes in
 * Nova's palette, glyph ramp and font. Fills its (positioned) parent.
 */
export default function AsciiBackdrop(props: GradientASCIIProps) {
  // 1x on phones/tablets, capped at 1.5x on desktop: the shader is fill-rate
  // bound, so this is the single biggest lever on both classes of device.
  const dpr = useAsciiDpr();

  return (
    <GradientASCII
      colors={DUSK}
      characters={CODE_GLYPHS}
      fontFamily={FONT}
      dpr={dpr}
      cellSize={16}
      density={0.85}
      glyphOpacity={0.9}
      glow={0.35}
      flicker={0.25}
      softness={0.6}
      gradientOpacity={0.55}
      grain={0.06}
      scrambleRadius={0.12}
      clickEffect="wave"
      {...props}
    />
  );
}
