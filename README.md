# Swept: Language for Machine Learning

Swept is a small statically typed language with a hand-written compiler in C11 (no parser generators, no dependencies). The compiler, `swp`, reads a `.sw` file, checks it, translates it to C and calls `gcc` to build an executable.

**Status: early work in progress.** Today the language has variables, constants, arithmetic, comparisons, boolean logic, blocks and `print`. The machine-learning side (tensors, shapes, models) is not implemented yet. The lexer already reserves `shape`, `model` and the `@` matrix-multiply token, but nothing past the lexer uses them.

## Example

The repo's example, [`examples/hello.sw`](examples/hello.sw):

```text
let x = 1 + 2 * 3;
const y = 4.0;
print(x);
print(y);
print(1 + );
```

The last line is a syntax error. The compiler stops before generating any code and reports where:

```text
hello.sw:5:11: Error: expected expression
print(1 + );
          ^
```

Without that line the program prints `7` and `4`. For those four lines `swp` writes this C file:

```c
#include <stdio.h>
#include <math.h>

int main(void)
{
int x = (1 + (2 * 3));
const float y = 4.0;
printf("%d\n", x);
printf("%g\n", y);
return 0;
}
```

Types are inferred, so there are no type annotations. Other checks produce errors such as these:

```text
c.sw:2:1: Error: cannot assign to const
a = 2;
^

t.sw:1:11: Error: operands have different types
let a = 1 + 2.0;
          ^
```

## What the language supports today

| Feature | Notes |
|---|---|
| `let name = expr;` and `const name = expr;` | One name per declaration. `let a, b = ...` reports "multiple assignment is not supported yet". |
| `name = expr;` | Assignment. Assigning to a `const`, or to a different type, is an error. |
| `print(expr);` | Prints an int, float, bool, char or `null`. |
| `{ ... }` | A block with its own scope. |
| Types | `int`, `float`, `bool`, `char` and `null`, inferred from the expression. |
| Operators | `+ - * / %`, `< <= > >= == !=`, `&& ||`, unary `!` and `-`, parentheses. Arithmetic and ordering need two operands of the same numeric type, `!`, `&&` and `||` need `bool`. |
| Comments | `// line` and `/* block */`. |

Calls to anything other than `print` parse but are rejected by the type checker with "call is not supported yet". String literals are lexed, but the parser does not accept them yet.

## Compiler stages

All sources are in `compiler/src`, headers in `compiler/include`.

```text
.sw source
    │  Lexer.c         characters → tokens (keywords, operators, numbers, chars, strings, comments)
    ▼
    │  Parser.c        expression grammar: or → and → comparison → term → factor → unary → primary
    │  Expressions.c   expression node constructors
    │  Statements.c    let / const, assignment, print, blocks → statement list
    ▼
    │  Resolve.c       scopes: undeclared names, redeclaration, assignment to const
    ▼
    │  Type.c          type inference and checking, every expression gets a type
    ▼
    │  Codegen.c       typed AST → C source (build\<name>.c)
    ▼
    │  gcc             build\<name>.exe
```

Supporting modules: `Arena.c` (all AST memory is allocated from one arena and freed at the end), `Diag.c` (errors with `file:line:col`, the source line and a `^` marker), `Span.c` (source positions) and `Swept.c` (the command-line driver). The compiler runs the lexer once to count tokens and a second time to fill the token array, then stops at the first stage that reports an error.

## Build

Requirements: CMake 3.16 or newer, a C11 compiler, and `gcc` on the `PATH` (the compiler calls it to build your program).

```powershell
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

This produces `build/swp.exe`. [`path.ps1`](path.ps1) runs exactly these two commands, copies `swp.exe` to `~/bin` and adds that folder to your user `PATH`.

The driver currently uses Windows-only calls (`_popen`, `where gcc.exe`, `mkdir build`, `build\` paths), so the compiler builds and runs on Windows (MinGW-w64 `gcc`) only for now.

## Usage

```powershell
swp compile examples\hello.sw   # writes build\hello.c and build\hello.exe
swp run     examples\hello.sw   # compiles, then runs build\hello.exe
```

Output files go into a `build` folder in the current directory.

## Next steps

- Control flow and functions. The lexer already has tokens for `if`, `else`, `while`, `for`, `foreach`, `func`, `return`, `class`, `->`, `[` `]`, f-strings and `include`, but the parser does not use them yet.
- Strings as values.
- The ML-specific part: `shape`, `model` and the `@` operator exist only as tokens so far.
- Portable driver (no Windows-only calls) and automated tests / CI. There are none yet.
