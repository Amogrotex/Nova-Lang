import { cn } from "../utils/cn";

// Nova's keywords, as used in README.md and examples/.
const KEYWORDS = new Set([
  "fn",
  "let",
  "for",
  "while",
  "if",
  "else",
  "return",
  "import",
  "try",
  "catch",
  "break",
  "continue",
]);

const LITERALS = new Set(["true", "false"]);

const TOKEN =
  /(\/\/.*$)|("(?:[^"\\]|\\.)*")|(\b\d[\d_]*(?:\.\d+)?\b)|([A-Za-z_]\w*)|(=>|->|\.\.|[?!|&=<>+\-*/%^])/g;

type Piece = { text: string; className: string };

const STYLE = {
  comment: "text-zinc-500 italic",
  string: "text-emerald-300",
  interp: "text-orange-300",
  number: "text-orange-300",
  keyword: "text-fuchsia-400",
  type: "text-amber-300",
  literal: "text-orange-300",
  fn: "text-sky-300",
  op: "text-violet-300",
  plain: "text-zinc-200",
} as const;

function tokenizeLine(line: string): Piece[] {
  const out: Piece[] = [];
  let last = 0;
  TOKEN.lastIndex = 0;
  let m: RegExpExecArray | null;

  while ((m = TOKEN.exec(line))) {
    if (m.index > last) out.push({ text: line.slice(last, m.index), className: STYLE.plain });
    const [text, comment, str, num, ident, op] = m;

    if (comment) {
      out.push({ text, className: STYLE.comment });
    } else if (str) {
      str.split(/(\{[^}]*\})/g).forEach((part) => {
        if (!part) return;
        out.push({
          text: part,
          className: part.startsWith("{") && part.endsWith("}") ? STYLE.interp : STYLE.string,
        });
      });
    } else if (num) {
      out.push({ text, className: STYLE.number });
    } else if (ident) {
      let className: string = STYLE.plain;
      if (KEYWORDS.has(ident)) className = STYLE.keyword;
      else if (LITERALS.has(ident)) className = STYLE.literal;
      else if (/^[A-Z]/.test(ident)) className = STYLE.type;
      else if (line[TOKEN.lastIndex] === "(") className = STYLE.fn;
      out.push({ text, className });
    } else if (op) {
      out.push({ text, className: STYLE.op });
    }
    last = m.index + text.length;
  }

  if (last < line.length) out.push({ text: line.slice(last), className: STYLE.plain });
  return out;
}

type CodeProps = {
  code: string;
  /** 1-based line numbers to flag as errors */
  errorLines?: number[];
  lineNumbers?: boolean;
  className?: string;
};

export default function Code({ code, errorLines = [], lineNumbers = true, className }: CodeProps) {
  const lines = code.replace(/\n$/, "").split("\n");

  return (
    <pre
      className={cn(
        "thin-scroll overflow-x-auto font-mono text-[13px] leading-6 sm:text-sm sm:leading-7",
        className
      )}
    >
      <code className="block min-w-max">
        {lines.map((line, i) => {
          const isError = errorLines.includes(i + 1);
          return (
            <div
              key={i}
              className={cn(
                "flex px-4",
                isError && "bg-rose-500/10 shadow-[inset_2px_0_0_0] shadow-rose-400"
              )}
            >
              {lineNumbers && (
                <span className="w-8 shrink-0 select-none pr-4 text-right text-zinc-600">{i + 1}</span>
              )}
              <span className="whitespace-pre">
                {tokenizeLine(line).map((p, j) => (
                  <span key={j} className={p.className}>
                    {p.text}
                  </span>
                ))}
                {line.length === 0 && " "}
              </span>
            </div>
          );
        })}
      </code>
    </pre>
  );
}
