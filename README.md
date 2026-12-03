# 🪐 Nova — from scratch

A real programming language written **from scratch in pure C** — no Python, no LLVM, no dependencies, just a single native binary.

- **Lexer**, **recursive-descent parser**, **bytecode compiler**, and **stack VM** — all handwritten
- **Single ~250 KB binary**, zero dependencies
- Installs in one command: `sudo make install`
- **`niv`** package manager built-in, installs packages straight from GitHub (no server, no registry, no API key)
- Bootstrapping path: write a Nova compiler in Nova → Nova becomes self-hosting

## Install

```bash
make
sudo make install      # installs `nova` and `niv` to /usr/local/bin
```

To install to your home directory instead:
```bash
make install PREFIX=$HOME/.local
```

After install, you can run `nova` and `niv` from anywhere.

## Usage

```bash
nova                  # start the REPL
nova hello.nv         # run a program
nova -c 'print(42)'   # run code inline
nova --version
niv help              # package manager help
```

## Language tour

```ruby
// Variables
let x = 10;
let name = "Nova";
let pi = 3.14;

// Numbers and math
let a = 5 + 3 * 2;        // 11
let b = (5 + 3) * 2;      // 16
let c = 10 % 3;           // 1

// Strings
let greeting = "Hello, " + name;
print(greeting);
print(greeting[0]);       // "H"
print(len(greeting));     // 11

// Booleans & logic
if (x > 5 && !false) {
    print("yes");
} else {
    print("no");
}

// While loops
let i = 0;
while (i < 10) {
    print(i);
    i = i + 1;
}

// For loops
for (let i = 1; i <= 5; i = i + 1) {
    print(i);
}

// Functions + recursion
fn fib(n) {
    if (n < 2) { return n; }
    return fib(n - 1) + fib(n - 2);
}
print(fib(25));   // 75025

// Arrays
let a = [1, 2, 3];
a.push(4);
a[0] = 99;
print(a);         // [99, 2, 3, 4]

// Dictionaries
let person = {name: "Alice", age: 30};
person.city = "Berlin";
print(person.name);
print(keys(person));    // ["city","age","name"]

// File I/O
write_file("hello.txt", "hi from Nova");
let data = read_file("hello.txt");
print(data);

// Built-ins
print("Hello");
print(len("hi"));
let s = input("Your name: ");
let nums = range(0, 10);    // [0,1,...,9]
print(type(nums));          // "array"
let t = clock();            // seconds since epoch
let two = sqrt(4);          // 2
```

## The `niv` package manager

`niv` installs packages straight from Git repositories — no package server needed.

```bash
niv init                          # start a new project
niv install username/repo         # install from GitHub
niv install https://gitlab.com/u/repo.git   # or any Git URL
niv list                          # list installed packages
niv remove pkgname
```

Packages land in `./nova_pkg/<name>/`, and `import "name";` loads them from your code:

```c
import "mylib";                    // looks in ./nova_pkg/mylib/mylib.nv
```

## Project structure

```
include/     Header files (shared interfaces)
src/
  core.c     Safe allocation + error reporting
  lexer.c    Source text → tokens
  value.c    Runtime values (numbers, strings, arrays, functions)
  chunk.c    Bytecode chunks (instructions + constant pool)
  compiler.c Recursive-descent parser + bytecode emitter
  vm.c       Stack-based bytecode virtual machine
  builtin.c  Built-in functions (print, len, input, range, clock, ...)
  niv.c      Package manager (git-based)
  main.c     CLI entry point, REPL
examples/    Example Nova programs
Makefile     Build system
```

## Building

```bash
make          # produces ./nova and ./niv
make test     # run all examples
make clean    # remove build artifacts
```

Requires a C compiler (gcc or clang) and `make`. Both are preinstalled on macOS and nearly every Linux distro.

## Bootstrap roadmap (self-hosting)

1. ✅ **C bootstrap** (you are here) — a working compiler/VM in C
2. Add remaining features to Nova: string slicing, dictionaries, file I/O, `import` improvements, closures
3. Write a Nova tokenizer and parser *in Nova*
4. Write a Nova bytecode compiler *in Nova*
5. Write a Nova bytecode VM *in Nova*
6. Feed the Nova-in-Nova compiler to the C compiler — Nova compiles itself
7. Throw away the C bootstrap. Nova is now self-hosting.

## License

MIT. Hack on it.
