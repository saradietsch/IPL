# Report notes: Mini with dates (bullet points to rewrite)

## 1. The base language
- Mini is a small, dynamically typed imperative language. The compiler turns it into C++, which is then compiled and run.
- A program is a set of top-level functions, and one of them is `main`.
- Values: nil, booleans, numbers (double), strings.
- Statements: `var`, assignment, `print`, `if`/`else`, `for`, blocks, function calls, `return`.
- Expressions: literals, variables, grouping, unary `-` and `!`, `+ - *`, `< <= > >=`, `== !=`, `and`/`or` (short-circuit).
- Variables are block-scoped and bind to the nearest declaration. A variable can't be read in its own initializer.
- The compiler is a pipeline:
  - lexer (characters → tokens)
  - parser (tokens → AST)
  - resolver (binds names to declarations)
  - lowering (`for` → block + `while`)
  - codegen (AST → C++, using temporaries, left to right)
  - runtime (`mini::Value` and the operator helpers)
- Types are checked at runtime: every value is a `std::variant`, and helpers like `addValues` check the types and throw `RuntimeError`.
- Error formats:
  - compile time: `file:line:col: phase: message`
  - runtime: `runtime: message`
  - both exit with status 1

## 2. The change: a date type
### Purpose
- Programs often need dates: deadlines, the days between two events, "the date in 30 days".
- Without a date type, you'd store three numbers and handle month lengths and leap years yourself, which is easy to get wrong.
- A built-in type puts the calendar rules in one tested place.

### Example (from case 2)
- `var deadline = @2024-03-10;`
- `deadline + 7` → `2024-03-17`
- `deadline - @2024-03-01` → `9`
- `deadline < @2024-04-01` → `true`

### Design decisions (with reasons)
- **Date only, no time:** time adds hours and time zones, which means more work. Dates alone already have interesting rules (month lengths, leap years).
- **Literal syntax `@YYYY-MM-DD`:**
  - `@` isn't used anywhere else in Mini, so it doesn't clash with existing syntax.
  - Because it's a literal, the compiler can check it while compiling, so `@2023-02-29` is rejected before the program runs.
  - A function like `date(2023, 2, 29)` could only fail at runtime.
- **Stored as a day number** (days since 1970-01-01):
  - `date + 7` and `date - date` become plain integer arithmetic.
  - Month lengths and leap years only matter when converting to and from year-month-day.
  - The conversion uses Howard Hinnant's civil calendar algorithm. It starts the year in March, so the leap day is the last day of the year.
- **Reuse the existing operators** (`+`, `-`, comparisons) instead of adding new syntax. Wrong combinations give errors in the same style as the existing ones.

### Affected rules
- New token: `date := '@' digit{4} '-' digit{2} '-' digit{2}`
- Lexer checks:
  - year 1–9999, month 1–12
  - day between 1 and the length of that month
  - leap year: divisible by 4, except centuries not divisible by 400 (2000 is a leap year, 1900 is not)
- Lexer errors:
  - wrong shape (`@2024-1-5`, `@2024-01-011`) → `date literal must look like @YYYY-MM-DD`
  - right shape but not a real date → `invalid date '2023-02-29'`
- Syntax: `primary := … | date`. A date can be used anywhere an expression can.
- Type rules (checked at runtime):
  - `date + n`, `n + date` → date. `n` must be a whole number of days.
  - `date - n` → date
  - `date - date` → number of days (negative if the left date is earlier)
  - `date < <= > >= date` → bool; the earlier date is smaller
  - `==` / `!=` → true only for the same day; a date never equals a number
  - `print` shows `YYYY-MM-DD`
  - `date + date` → error `operator '+' cannot add two dates`
  - result before 0001-01-01 or after 9999-12-31 → error `date out of range (0001-01-01 to 9999-12-31)`. It's the same range a literal allows, so the literal rule and the arithmetic rule agree.
  - `date * x`, `date < number`, `number - date` → the existing "must be number" errors
- Unchanged: everything about numbers, strings, bools, nil, scoping and control flow.

### Where the code changed
- `runtime/mini_runtime.hpp` (~120 lines): `Date` type, conversion, the date cases in `+`, `-`, comparisons and print
- `src/lexer.cpp` (~67 lines): reading and validating the literal, leap-year rules
- `token.hpp` / `token.cpp`: the `Date` token kind and its value
- `ast.hpp` / `ast.cpp`: the `DateExpression` node and how it prints
- `parser.cpp`: 8 lines; `codegen.cpp`: 9 lines
- Resolver and lowering: **no changes**. A date contains no names, and both phases already let literals pass through. This shows the change fits the existing design.

## 3. Verification
- Kept the 14 original checks, added 8 for our six cases and 1 extra for the date range. All 23 pass (`evidence/solution_new_compiler.txt`).
- Exactly what we changed compared with week 9 is in `evidence/date_change.diff` (8 files, about 250 lines).
- The original 14 passing shows the shared core still works.
- Six cases:
  1. ordinary, core: recursive factorial in a loop → `1 2 6 24 120`, the same as before the change
  2. ordinary, date: deadline arithmetic → `2024-03-17`, `9`, `true`
  3. boundary: `@2024-02-28 + 1` → `2024-02-29` (leap year); `@2023-02-28 + 1` → `2023-03-01`
  4. boundary: add 1 day three times from `@2024-12-30` in a loop → `2024-12-31`, `2025-01-01`, `2025-01-02`
  5. error at compile time: `@2023-02-29` → `2:9: lex: invalid date '2023-02-29'`, exit 1
  6. error at runtime: two dates added → `check` passes, `run` gives `runtime: operator '+' cannot add two dates`, exit 1
- Cases 2–6 test the change directly. The old week 9 compiler rejects all of them with `unexpected character '@'`.
- Extra manual tests:
  - `@2000-02-28 + 1` → `2000-02-29`
  - `@1900-02-28 + 1` → `1900-03-01`
  - `@1969-12-31 + 1` → `1970-01-01`
  - `date + 1.5` → error

## 4. Explanation of a valid run (case 2)
Full output of every phase is in `evidence/case2_trace.txt`.
- **Lexer:** sees `@` at 2:18 and reads `2024`, `-`, `03`, `-`, `10`. The next character is `;`, so the literal ends. March has 31 days, so the date is valid. Token: `DATE "@2024-03-10" = 2024-03-10`.
- **Parser:** turns each `DATE` token into a `DateExpression`. The rest uses the normal grammar, e.g. `(binary + (variable deadline) (number 7))`.
- **Resolver:** binds `deadline` to declaration 0 and skips the dates, since they contain no names. **Lowering:** there's no `for`, so nothing changes.
- **Codegen:** each date becomes `mini::Value{mini::makeDate(2024, 3, 10)}`. The operators use the normal helpers `addValues`, `subtractValues` and `lessValues`.
- **Runtime:**
  - `makeDate(2024, 3, 10)` → day **19792**
  - `+ 7` → 19799 → printed as `2024-03-17`
  - `- @2024-03-01` (day 19783) → 19792 − 19783 = `9`
  - `< @2024-04-01` (day 19814) → 19792 < 19814 → `true`
  - exits with status 0
- **Key point:** the arithmetic never looks at month lengths. That's why crossing a month or year end (case 4) needs no special code.

## 5. Explanation of an error (case 5)
Full output is in `evidence/case5_trace.txt`.
- The lexer reaches `@` at 2:9 and reads `2023`, `02`, `29`. The shape is correct.
- Calendar check: 2023 isn't divisible by 4, so it's not a leap year and February has 28 days. 29 > 28, so the date is invalid.
- The lexer throws a `CompileError` in the lex phase. The output is `inputs/case5_invalid_date.mini:2:9: lex: invalid date '2023-02-29'`, exit 1.
- Lexing is the first phase, so nothing else runs: no AST, no C++, no program. Even `check` and `tokens` fail.
- **Why at compile time:**
  - The date is written in the source, so everything needed to judge it is known before the program runs.
  - The error points to the exact line and column.
  - Every `Date` that exists at runtime is guaranteed to be a real date.
- **Contrast with case 6:** both dates are valid, so `check` passes. The error only appears at runtime because Mini is dynamically typed, the same as `"a" * 2` in the base language.

## 6. Limitations
- No time of day, no time zones, no built-ins for today's date or for the year, month or weekday.
- Dates only go from 0001-01-01 to 9999-12-31. Literals have four year digits, and arithmetic stays in the same range so every result can be written as a literal. Leaving the range is a runtime error: `date out of range`.

## Appendices
- A: grammar (`token`, `date`, the updated `primary` rule)
- B: test records (`checks/CASES.json`, the `evidence/` files)
- C: source code (`// DATE:` marks the new code) and `RUN_GUIDE.md`

## Run guide (short)
- Put `C:\msys64\ucrt64\bin` on PATH (needed on Windows, otherwise exit code 3221225785).
- Build: `cmake -S . -B build -G Ninja`, then `cmake --build build`
- Run: `./build/minic.exe run <file>`. Other commands: `tokens`, `ast`, `lower`, `check`, `cpp`.
- Test: `python CHECK_PROJECT.py --mode solution --compiler ./build/minic.exe` → 23/23
- If the checker says "changed fixture", the `.mini` files have CRLF line endings. Convert them to LF.

## Example program: `examples/study_plan.mini`
- Plans weekly study sessions before an exam. It uses dates in a function parameter, a `return`, a loop, an `if` comparison and assignment.
- Output: `21` days left, then `2024-12-27`, `2025-01-03`, and `too late, that is exam day`. The third session lands exactly on the exam date, so `session < exam` is false.
