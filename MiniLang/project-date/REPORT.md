# Mini with dates: adding a `date` value type

**Route A: one original improvement**

## 1. The base language

Mini is a small, dynamically typed imperative language. Our compiler translates it to C++, which is then compiled by the host compiler and run. A program is a set of top-level functions, one of which is `main`.

- **Values:** `nil`, booleans, numbers (double precision) and strings.
- **Statements:** `var` declarations, assignment, `print`, `if`/`else`, `for` loops, blocks, function calls, and `return`.
- **Expressions:** literals, variables, grouping, unary `-` and `!`, binary `+ - *`, comparisons `< <= > >=`, equality `== !=`, and short-circuit `and`/`or`.
- **Scoping:** variables are block-scoped and bind to the nearest declaration. A variable cannot be read in its own initializer.

The compiler is a pipeline of separate phases:

| Phase | File | Job |
|---|---|---|
| Lexer | `lexer.cpp` | characters → tokens |
| Parser | `parser.cpp` | tokens → syntax tree (AST) |
| Resolver | `resolver.cpp` | binds every name to its declaration |
| Lowering | `lower.cpp` | rewrites `for` into a block containing `while` |
| Code generation | `codegen.cpp` | AST → C++ using temporaries, evaluated left to right |
| Runtime | `mini_runtime.hpp` | the value type `mini::Value` and the operators |

Type checking is dynamic. Every value in a running program is a `mini::Value` (a C++ `std::variant`). Each operator is a runtime helper such as `addValues`, which checks the operand types and throws `RuntimeError` when they are wrong. Compile-time errors are reported as `file:line:col: phase: message`. Runtime errors are printed as `runtime: message`. Both exit with status 1.

## 2. The change: a `date` type

### Purpose
Programs often need to work with calendar dates: deadlines, the number of days between two events, "what date is it in 30 days". In the base language a programmer would have to store a date as three numbers and handle month lengths and leap years by hand, which is easy to get wrong. We added dates as a built-in value type, so the calendar rules live in one tested place.

### What the programmer sees
```
var deadline = @2024-03-10;    // a date literal
print deadline + 7;            // 2024-03-17
print deadline - @2024-03-01;  // 9
print deadline < @2024-04-01;  // true
```

### Design decisions
1. **Date only, no time of day.** Times bring hours, minutes and time zones. Leaving them out keeps the change small, while dates alone already have interesting rules (month lengths, leap years).
2. **A literal, `@YYYY-MM-DD`.** The `@` is not used anywhere else in Mini, so it cannot clash with existing syntax. Because a date is a literal, the compiler can check it **at compile time**: `@2023-02-29` is rejected before the program ever runs. A built-in function like `date(2023, 2, 29)` could only fail at runtime.
3. **Stored as a day number.** At runtime a date is `Date{days}`, the number of days since 1970-01-01. This makes `date + 7` and `date - date` plain integer arithmetic. Month lengths and leap years only matter when converting a date to or from year-month-day. We use Howard Hinnant's well-known civil calendar algorithm for that conversion. It shifts the year to start in March, so the leap day falls at the end of the year and every other month has a fixed position.
4. **Reuse the existing operators.** We extended `+`, `-` and the comparisons rather than adding new syntax. Wrong combinations produce runtime errors in the same style as existing type errors.

### Affected rules

**Lexical grammar (new token):**
```
date  := '@' digit digit digit digit '-' digit digit '-' digit digit
```
The year must be between 0001 and 9999, the month between 1 and 12, and the day between 1 and the length of that month. February has 29 days when the year is divisible by 4, except century years not divisible by 400 (so 2000 is a leap year and 1900 is not). A date with the wrong shape (`@2024-1-5`, `@2024-01-011`) gives `date literal must look like @YYYY-MM-DD`. A well-formed date that does not exist gives `invalid date '…'`.

**Syntax:** `primary := … | date`. A date is a primary expression, like a number or a string, so it works everywhere an expression does: in variables, arguments, return values and conditions.

**Type rules (runtime):**

| Expression | Result | Notes |
|---|---|---|
| `date + n`, `n + date` | date | `n` must be a whole number of days, otherwise an error |
| `date - n` | date | |
| `date - date` | number | the days between them (negative if the left date is earlier) |
| `date < <= > >= date` | bool | an earlier date is smaller |
| `date == x`, `date != x` | bool | true only for the same day; a date never equals a number |
| `print date` | | prints `YYYY-MM-DD` |
| `date + date` | error | `operator '+' cannot add two dates` |
| result before 0001-01-01 or after 9999-12-31 | error | `date out of range (0001-01-01 to 9999-12-31)`, the same range a literal may have |
| `date * x`, `date < number`, `number - date`, … | error | the existing "must be number" errors |

The unchanged rules are just as important: all number, string, boolean and nil behaviour is exactly as before, and the resolver, lowering and control flow did not change at all.

### Where the change lives
| File | Lines added | What |
|---|---|---|
| `runtime/mini_runtime.hpp` | ~120 | `Date` type, day conversion, date cases in `+`, `-`, comparisons, printing |
| `src/lexer.cpp` | ~67 | reading and validating `@YYYY-MM-DD`, leap-year rules |
| `src/token.hpp`, `token.cpp` | ~18 | `TokenKind::Date` and its year/month/day value |
| `src/ast.hpp`, `ast.cpp` | ~19 | `DateExpression` node and its AST printout |
| `src/parser.cpp` | 8 | date token → `DateExpression` |
| `src/codegen.cpp` | 9 | `DateExpression` → `mini::makeDate(y, m, d)` |

The resolver and lowering needed **no changes**. A date literal contains no names, and both phases already let literals pass through untouched. This shows that the change fits into the existing design instead of working around it.

## 3. Verification

We kept all 14 original checks of the shared language, added eight checks over our six cases, and one extra check for the date range. All 23 pass (`evidence/solution_new_compiler.txt`). Exactly what we changed compared with the supplied week 9 code is in `evidence/date_change.diff`. The original checks passing shows that the shared core still behaves correctly.

| # | Kind | Program | Expected and actual result |
|---|---|---|---|
| 1 | ordinary (core) | recursive `factorial` in a `for` loop | `1 2 6 24 120`, the same as the unchanged compiler |
| 2 | ordinary (date) | deadline + 7, minus a date, compared | `2024-03-17`, `9`, `true` |
| 3 | boundary | `@2024-02-28 + 1` and `@2023-02-28 + 1` | `2024-02-29` (leap year) and `2023-03-01` (not) |
| 4 | boundary | add 1 day three times from `@2024-12-30` in a loop | `2024-12-31`, `2025-01-01`, `2025-01-02` |
| 5 | error (compile) | `print @2023-02-29;` | exit 1: `2:9: lex: invalid date '2023-02-29'`; `check` already fails |
| 6 | error (runtime) | `print @2024-01-01 + @2024-01-02;` | `check` passes (exit 0); `run` exits 1: `runtime: operator '+' cannot add two dates` |

Cases 2–6 exercise the change directly. Running them on the unchanged week 9 compiler fails with `lex: unexpected character '@'`, which shows the feature is new. Beyond the six cases, we also tested by hand: `@2000-02-28 + 1` gives `2000-02-29` (a 400-year leap year), `@1900-02-28 + 1` gives `1900-03-01`, `@1969-12-31 + 1` gives `1970-01-01` (crossing day 0), and `date + 1.5` is rejected as not a whole number of days. An extra check (`inputs/extra_out_of_range.mini`) shows `@9999-12-30 + 1` giving `9999-12-31`, and `@9999-12-31 + 1` giving the range error.

## 4. Detailed explanation: a valid execution (case 2)

```
fun main() {
  var deadline = @2024-03-10;
  print deadline + 7;
  print deadline - @2024-03-01;
  print deadline < @2024-04-01;
}
```
Full outputs of every phase are in `evidence/case2_trace.txt`.

1. **Lexing.** At line 2, column 18 the lexer sees `@` and calls `date()`. It reads four digits (2024), `-`, two digits (03), `-`, two digits (10). The next character is `;`, which is not a letter or digit, so the literal ends there. March has 31 days and 10 ≤ 31, so the date exists. The lexer produces `DATE 2:18 "@2024-03-10" = 2024-03-10`. The other two dates are lexed the same way. `+`, `7` and `<` are ordinary tokens.
2. **Parsing.** `primary()` turns each `DATE` token into a `DateExpression`. The rest is the existing grammar: `(var deadline (date 2024-03-10))`, `(binary + (variable deadline) (number 7))`, and so on.
3. **Resolving and lowering.** The resolver binds the three uses of `deadline` to declaration 0. Date nodes contain no names, so the resolver skips them. There is no `for`, so lowering leaves the tree unchanged.
4. **Code generation.** Each date becomes a temporary built at runtime, for example `const mini::Value mini_temp_0 = mini::Value{mini::makeDate(2024, 3, 10)};`. The operators become calls to the normal helpers: `addValues`, `subtractValues`, `lessValues`.
5. **Runtime.** `makeDate(2024, 3, 10)` converts the date to day number **19792**.
   - `addValues(Date{19792}, 7.0)`: the left value is a date and the right is a number. 7 is a whole number, so the result is `Date{19799}`. Printing converts 19799 back to year-month-day: `2024-03-17`.
   - `subtractValues(Date{19792}, Date{19783})`: both are dates, so the result is the number `19792 − 19783 = 9`.
   - `lessValues(Date{19792}, Date{19814})`: both are dates, so the result is `19792 < 19814`, which is `true`.

   The program prints `2024-03-17`, `9`, `true` and exits with status 0.

Month lengths are never consulted during the arithmetic. They only matter when converting to and from a day number. That is why adding 7 days across a month end, or 1 day across a year end (case 4), needs no special code.

## 5. Detailed explanation: an error case (case 5)

```
fun main() {
  print @2023-02-29;
}
```
1. The lexer reaches `@` at line 2, column 9 and reads `2023`, `02`, `29`. The **shape** is correct, so this is not a "must look like @YYYY-MM-DD" error.
2. It then checks the **calendar**. The month 2 is in range. `daysInMonth(2023, 2)` asks `isLeapYear(2023)`: 2023 is not divisible by 4, so it is not a leap year and February has 28 days. Since 29 > 28, the date does not exist.
3. The lexer throws `CompileError(Phase::Lex, …, "invalid date '2023-02-29'")` with the span of the whole literal. The driver prints `inputs/case5_invalid_date.mini:2:9: lex: invalid date '2023-02-29'` and exits with status 1.
4. Because this is the first phase, nothing after it runs: no AST, no C++, no program. Even `minic check` and `minic tokens` fail (`evidence/case5_trace.txt`).

**Why at compile time?** The date is written literally in the source, so everything needed to judge it is known before the program runs. Rejecting it early points the programmer to the exact line and column. It also guarantees that every `Date` that exists at runtime is a real calendar date, so the runtime never has to handle an impossible one.

Compare this with **case 6** (`@2024-01-01 + @2024-01-02`). Both dates are valid, so `check` succeeds. The error only appears at runtime, because Mini is dynamically typed: the compiler does not track what type a value has, and `addValues` discovers the two dates when it runs. This matches how the base language already treats `"a" * 2`.

## 6. Limitations
- No time of day or time zones. There are no built-in functions to get today's date or to read a date's year, month or weekday.
- Dates are limited to the years 0001–9999. This is because a literal has four year digits, and arithmetic must stay inside the same range so every result can be written back as a literal. Going outside the range is a runtime error, `date out of range (0001-01-01 to 9999-12-31)`.

## 7. Team contributions
<!-- TODO: fill in who did what. Keep it honest and match the git history. -->

| Team member | Contributions |
|---|---|
| Sara Dietsch | TODO |
| Julia Durfee | TODO |

Tools used: TODO (for example any AI assistance, if the course asks you to declare it)

## Appendix A: lexical and syntax changes
```
token   := … | date
date    := '@' digit{4} '-' digit{2} '-' digit{2}      (must be a real calendar date)
primary := number | string | "true" | "false" | "nil" | date
         | identifier | identifier "(" arguments? ")" | "(" expression ")"
```

## Appendix B: test records
- `checks/CASES.json`: all 23 checks with their expected output
- `evidence/solution_new_compiler.txt`: checker result (23/23 PASS)
- `evidence/date_change.diff`: every line we changed compared with the supplied week 9 code
- `evidence/solution_report.json`: actual stdout, stderr and exit status of every check
- `evidence/case2_trace.txt`, `evidence/case5_trace.txt`: phase-by-phase outputs used in sections 4 and 5

## Appendix C: source
The full source is in `project-date/`. The new code is marked with `// DATE:` comments. See `RUN_GUIDE.md` to build and run it.
