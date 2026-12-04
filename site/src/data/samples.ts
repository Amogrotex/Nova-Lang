export type OutLine = { text: string; tone?: "dim" | "ok" | "err" | "warn" | "hint" };

export type Sample = {
  id: string;
  title: string;
  blurb: string;
  file: string;
  code: string;
  errorLines?: number[];
  ok: boolean;
  output: OutLine[];
};

/** Code and outputs taken from the README language tour and examples/. */
export const SAMPLES: Sample[] = [
  {
    id: "tour",
    title: "Variables, arrays, dictionaries",
    blurb: "Slicing, C-style loops and dicts — the first half of the language tour.",
    file: "tour.nv",
    ok: true,
    code: `// Variables, strings, and slicing
let name = "Nova";
print("Hello, " + name);
print(name[0:2]);                  // No

// Arrays and C-style loops
let numbers = [1, 2, 3];
numbers.push(4);
for (let i = 0; i < len(numbers); i = i + 1) {
    print(numbers[i]);
}

// Dictionaries
let person = {name: "Ada", age: 36};
person.age = 37;
print(person.name, person["age"]); // Ada 37`,
    output: [
      { text: "Hello, Nova" },
      { text: "No" },
      { text: "1" },
      { text: "2" },
      { text: "3" },
      { text: "4" },
      { text: "Ada 37" },
    ],
  },
  {
    id: "fib",
    title: "Functions and recursion",
    blurb: "fib(10) is 55. There are no closures yet, so recursion does the work.",
    file: "fib.nv",
    ok: true,
    code: `fn fib(n) {
    if (n < 2) { return n; }
    return fib(n - 1) + fib(n - 2);
}

print(fib(10));

// The tour runs it in a loop, too
let total = 0;
for (let i = 0; i < 10; i = i + 1) {
    total = total + fib(i);
}
print(total);`,
    output: [{ text: "55" }, { text: "88" }],
  },
  {
    id: "errors",
    title: "Errors you can catch",
    blurb: "error() raises a message and catch (message) receives it. That is the whole model.",
    file: "try_catch.nv",
    ok: true,
    code: `// Errors
try {
    error("something went wrong");
} catch (message) {
    print("Caught: " + message);
}

print("still running");`,
    output: [{ text: "Caught: something went wrong" }, { text: "still running" }],
  },
  {
    id: "gc",
    title: "The garbage collector",
    blurb: "A precise mark-and-sweep. gc() collects now; gc_stats() reports what happened.",
    file: "gc.nv",
    ok: true,
    code: `for (let i = 0; i < 1000000; i = i + 1) {
    let temporary = "garbage " + str(i);   // freed once it is unreachable
}
gc();                 // collect right now instead of waiting
print(gc_stats());    // {live_bytes, freed_bytes, collections, threshold, enabled}`,
    output: [
      {
        text: "{threshold: 262144, live_bytes: 5400, freed_bytes: 85777780, collections: 384, enabled: true}",
        tone: "dim",
      },
      { text: "freed once unreachable — try --gc-stress to collect at every safe point", tone: "hint" },
    ],
  },
];
