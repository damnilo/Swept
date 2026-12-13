# Swept: Language for Machine Learning

[![License: MIT](https://img.shields.io/github/license/damnilo/Swept)](LICENSE)

Swept is a small statically typed language with a hand-written compiler in C11 (no parser generators, no dependencies). The compiler, `swp`, reads a `.sw` file, checks it, translates it to C and calls `gcc` to build an executable.

**Status: early work in progress.** Today the language has variables, constants, arithmetic, comparisons, boolean logic, blocks, `if`/`else`, `while`, range `for` loops, functions with calls, `return` and `print`. The machine-learning side (tensors, shapes, models) is not implemented yet. The lexer already reserves `shape`, `model` and the `@` matrix-multiply token, but nothing past the lexer uses them.

## Highlights

- **Hand-written pipeline in C11:** lexer, recursive-descent parser, name resolution, type checker and C code generator, with all AST memory held in one bump arena.
- **Static typing with inference:** `int`, `float`, `bool`, `char` and `null`; there are no type annotations on variables. No implicit conversion between `int` and `float`.
- **Control flow and functions:** `if`/`else`, `while`, `for i in a..b`, an `if` expression, and `func` with typed parameters, positional or named arguments, and an optional or inferred return type. Recursion works.
- **Readable errors:** one message with `file:line:col`, the source line and a `^` marker under the offending token. Compilation stops at the first error.
- **Transpiles to C:** `swp` writes `build/<name>.c` and builds it with `gcc -lm`. The driver runs on Windows and Linux.

## Example

The repo's example, [`examples/hello.sw`](examples/hello.sw):

```text
let a = 'a';
let b = 5 + 5 * 3;

let c = 5;

print(a);
print(b);

if b < c {
	print(c);
} else {
	print(b);
}

for i in 0..b {
	c = c + i;
}

print(c);

func add(x: int, y:int): int {
	return x + y;
}

let t = add(c, b);
print(t);
```

Running it prints:

```text
a
20
20
195
215
```

Errors point at the source. For example, `print(1 + );` on line 3:

```text
synerr.sw:3:11: Error: expected expression
print(1 + );
          ^
```

## Language

| Feature | Syntax and notes |
|---|---|
| Declarations | `let name = expr;`, `const name = expr;`. One name per declaration; `let a, b = ...` reports "multiple assignment is not supported yet". |
| Assignment | `name = expr;`. Assigning to a `const`, or a value of a different type, is an error. |
| Output | `print(expr);` prints an `int`, `float`, `bool` (`true`/`false`), `char` or `null`. |
| Blocks | `{ ... }` introduces a new scope; inner blocks may shadow outer names. |
| Conditionals | `if cond { ... }`, optionally `else { ... }`. There is no `else if`; nest an `if` inside the `else` block. |
| If expression | `let y = if cond { a } else { b };` Both branches are required and must have the same type. |
| Loops | `while cond { ... }`, `for i in low..high { ... }` (from `low` up to, not including, `high`; bounds must be `int`). |
| Functions | `func name(p: type, ...): ret { ... }`. Parameter types are required. The return type after `:` is optional and otherwise inferred from `return`. Calls take positional arguments or named arguments (`f(y = 1, x = 5)`). |
| Types | `int`, `float`, `bool`, `char`, `null`, inferred from the expression. |
| Operators | `+ - * / %`, `< <= > >= == !=`, `&& \|\|`, unary `!` and `-`, parentheses. Arithmetic and ordering need two operands of the same numeric type; `!`, `&&` and `\|\|` need `bool`; `==` and `!=` need two operands of the same type. Float `%` becomes `fmodf`. |
| Literals | Integers, floats (including exponents such as `1e3`), `true`, `false`, `null`, chars in single quotes with `\\`, `\'`, `\n`, `\t` and `\0` escapes. |
| Comments | `// line` and `/* block */`. |

## Compiler stages

All sources are in `compiler/src`, headers in `compiler/include`.

```mermaid
flowchart LR
    S[".sw source"] --> L["Lexer.c<br/>tokens"]
    L --> P["Parser.c + Statements.c<br/>+ Expressions.c<br/>AST"]
    P --> R["Resolve.c<br/>scopes, names, const"]
    R --> T["Type.c<br/>inference and checks"]
    T --> C["Codegen.c<br/>build/&lt;name&gt;.c"]
    C --> G["gcc -lm<br/>build/&lt;name&gt;"]
```

Supporting modules: `Arena.c` (all AST memory comes from one arena and is freed at the end), `Diag.c` (error messages), `Span.c` (source positions) and `Swept.c` (the command-line driver). The lexer runs once to count tokens and a second time to fill the token array. The compiler stops at the first stage that reports an error.

## Build

Requirements: CMake 3.16 or newer, a C11 compiler, and `gcc` on the `PATH` (`swp` calls it to build your program).

```bash
# Linux
cmake -S . -B build -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

```powershell
# Windows
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

This produces `build/swp` on Linux and `build/swp.exe` on Windows. [`path.sh`](path.sh) (Linux) and [`path.ps1`](path.ps1) (Windows) run the build, copy `swp` to `~/bin` and add that folder to your `PATH`.

## Usage

```bash
swp compile examples/hello.sw   # writes build/hello.c and build/hello
swp run     examples/hello.sw   # runs build/hello
```

`run` does not compile the file: compile it first, otherwise `swp` reports "compile the file before running it". Output files go into a `build` folder in the current directory (created if needed); on Windows the executable is `build\hello.exe`.

## Project structure

```text
compiler/include/   headers
compiler/src/       lexer, parser, resolver, type checker, code generator, driver
examples/hello.sw   example program
path.sh, path.ps1   build and install scripts for Linux and Windows
CMakeLists.txt
LICENSE
```

## Limitations and next steps

- `foreach` parses but is rejected with "foreach is not supported yet".
- Functions do not see global variables: a function that reads one passes the type checker, but the generated C fails to compile. The same happens when a function is stored in a variable (`let f = dbl;`).
- A function can only be called after it is defined, even when its return type is written out. A function can be defined without a `return`, and then its result is undefined.
- A call cannot be a statement on its own, so a function is used through its return value (`let t = f(x);`).
- String literals and f-strings are lexed, but the parser does not accept them yet. `class`, `include` and `->` are only tokens so far.
- The ML-specific part: `shape`, `model` and `@` exist only as tokens.
- No automated tests or CI yet.

## License

[MIT](LICENSE)
