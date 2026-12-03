# Nova self-hosting roadmap — working notes

Goal: make Nova compile itself. Stages:

| Stage | What it is | Runs on |
|-------|------------|---------|
| 0 | C bootstrap (`nova` binary): lexer, parser, compiler, VM | native |
| 1 | `selfhost/*.nv` — lexer, parser, compiler, VM written in Nova, compiled by stage 0 | stage-0 VM |
| 2 | `selfhost/*.nv` compiled by the stage-1 compiler | stage-1 VM (written in Nova) |
| 3 | `selfhost/*.nv` compiled by the stage-2 compiler | stage-2 VM |

**Status: the fixpoint is reached.** The bytecode the stage-1 toolchain emits
for every `selfhost/*.nv` file is byte-identical to the bytecode the stage-2
toolchain emits for the same file, so stage 2 and stage 3 are the same image.
A third copy of the toolchain can also be compiled *and run* on top of that
(`nova selfhost/main.nv selfhost/main.nv selfhost/main.nv …`) and produces the
same bytecode again.

## Step 2 — features and fixes in the C bootstrap (done)

Language / VM:
- `x[a:b]` slicing for strings and arrays (`OP_SLICE`).
- Fixed: functions declared in a local scope left their stack slot empty.
- Fixed: `break` / `continue` / `return` out of a `try` block leaked exception
  handlers, so a later error could be caught by a `try` that had already exited.
- Fixed: `for (let i; ...)` never stored the initial `nil`.
- Fixed: `len(x)` returned `0` for anything that is not a string, array or
  dict; it now raises the same error `x.len` does.
- Fixed: a `/*` comment that is never closed was silently accepted.
- Fixed: diagnostics printed `Error<msg>` / `Runtime Error<msg>` with no
  separator, and the column of a lexer error was uninitialised.
- `import` now loads each module once.
- Globals are indexed by a hash table (was a linear scan).
- Object tracking is O(1) (was O(n) per allocation, which made every program
  quadratic).
- Strings keep their length through `+`, `print` (embedded NUL bytes).

Builtins added: `write`, `globals`, `has`, `join`, `exit`.
Tooling: `nova --dump file.nv` prints a canonical listing of the bytecode;
`nova file.nv args…` passes the remaining arguments to the program.

Dictionaries and file I/O were already in the bootstrap. Closures were not
added (see below).

## Steps 3–5 — Nova in Nova (`selfhost/`)

- `opcodes.nv`  opcode numbers, names and sizes (mirror of `chunk.h`)
- `lexer.nv`    source text -> token array
- `compiler.nv` Pratt parser + bytecode emitter (mirrors `src/compiler.c`)
- `vm.nv`       stack VM for the same bytecode (mirrors `src/vm.c`)
- `dump.nv`     canonical bytecode listing (mirrors `nova --dump`)
- `main.nv`     driver: `nova selfhost/main.nv [--dump] file.nv [args...]`

A compiled function is `["fn", name, arity, code, consts, lines]`. The Nova VM
runs the same bytecode the C VM runs, so its results can be diffed directly:
same listing, same output, same exit status, same error message.

Two details make the toolchain agree with the C VM on function values:

- A guest function is an array to the host, so `print`, `write` and `type()`
  are intercepted by the VM: they report `<fn name>` / `<native fn name>` and
  `"function"`, while `str`, `+` and `join` still see `<object>`, exactly as
  `nova_val_to_cstr` does. `len`, `keys`, `join`, `append`, `push`, slicing and
  `.len` reject a function the way the C VM does.
- The toolchain's own code must keep seeing functions as arrays, so it uses
  `__host_type`, the host's `type()`, which each stage hands to the next one
  through `builtin_globals()` in `main.nv`. `is_fn` checks for a seventh array
  element instead of calling `len()`, which would be rejected for a function.

## Step 6 — Nova compiles itself (done)

```sh
./nova selfhost/main.nv examples/fizzbuzz.nv                          # stage 1
./nova selfhost/main.nv selfhost/main.nv examples/fizzbuzz.nv         # stage 2
./nova selfhost/main.nv selfhost/main.nv selfhost/main.nv --dump selfhost/vm.nv
```

## Verification

`tests/run_tests.sh` (differential, all sections must agree):

1. Bytecode: every program compiles to the same bytes with the C compiler and
   with the Nova-in-Nova compiler (`--dump` diff).
2. Behaviour: every program prints the same and exits the same on the C VM and
   on the Nova-in-Nova VM.
3. Diagnostics: every program in `tests/bad` is rejected by both compilers
   with the same first line (`<file>:<line>: Error: <message>`).
4. Runtime errors: every program in `tests/rt` fails on both VMs with the same
   message and exit status.
5. Bootstrap: `selfhost/*.nv` compiled by stage 1 and by stage 2 gives
   identical bytecode, and the stage-2 toolchain runs a program like the C VM.
6. Deep bootstrap (`--deep`): stage 2 compiles *and runs* a third copy of the
   toolchain, whose bytecode matches stage 1 as well.

Current results: 96 checks with `--quick`, 103 with the default run, 106 with
`--deep`; 0 failures.

## Deliberately not done yet

- Closures / upvalues. Nothing in the compiler needs them (all parser state is
  global, as in the C version), and they would add upvalue machinery to two
  compilers and two VMs.
- `for ... in` loops (still a clean compile error).
- Step 7 in the literal sense (no C at all) needs a native backend; see below.

## Limits worth knowing

- The C VM has no garbage collector, and every value of a Nova VM running on
  it is an object that lives until exit. Nested stages therefore get expensive
  fast: stage 3 needs about 0.5 GB for `opcodes.nv` / `main.nv` / `dump.nv`,
  1.5 GB for `lexer.nv`, and more than 2 GB for `vm.nv` and `compiler.nv`.
- The Nova toolchain cannot use a builtin name (`print`, `len`, `str`, `error`,
  `type`, `args`, `globals`, …) for a top-level function or variable: it would
  shadow the builtin the toolchain itself needs.

## Step 7 — what is left

The compiler is self-hosting, but it still needs the C VM to run. The options:

1. **Drop the C compiler, keep the C VM.** Ship the stage-1 image of
   `selfhost/*.nv` inside the `nova` binary (or load it at start-up) so that
   `nova file.nv` is compiled by Nova; delete `src/lexer.c` and
   `src/compiler.c`. This needs a bytecode (de)serialiser.
2. **Native backend.** Make the Nova-in-Nova compiler emit machine code (or C
   source) so a Nova program can become a standalone executable; then the C
   VM can go too.
