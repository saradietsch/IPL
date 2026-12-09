# Mini with dates

Course repository for *Introduction to Programming Languages*. It holds the weekly steps of the guided Mini compiler (`MiniLang/weekNN-start` and `-solution`) and our team project: **Mini with a built-in `date` type**.

## Purpose
Mini is a small, dynamically typed language whose compiler translates programs into C++. Our improvement adds calendar dates as a value type:

```
var deadline = @2024-03-10;    // date literal, checked while compiling
print deadline + 7;            // 2024-03-17
print deadline - @2024-03-01;  // 9 (days between)
print deadline < @2024-04-01;  // true
```

Impossible dates such as `@2023-02-29` are rejected by the compiler. Wrong combinations such as adding two dates, or going outside 0001–9999, are runtime errors.

## Where things are
| What | Where |
|---|---|
| Project (source, tests, evidence) | [MiniLang/project-date/](MiniLang/project-date/) |
| Report | [MiniLang/project-date/REPORT.md](MiniLang/project-date/REPORT.md) |
| Run guide (full details) | [MiniLang/project-date/RUN_GUIDE.md](MiniLang/project-date/RUN_GUIDE.md) |
| Test cases | [MiniLang/project-date/inputs/](MiniLang/project-date/inputs/) (`case1`–`case6`, `extra_out_of_range`) |
| Expected test results | [MiniLang/project-date/checks/CASES.json](MiniLang/project-date/checks/CASES.json) |
| Test output and traces | [MiniLang/project-date/evidence/](MiniLang/project-date/evidence/) |
| Our changes compared with the supplied week 9 code | [MiniLang/project-date/evidence/date_change.diff](MiniLang/project-date/evidence/date_change.diff) |
| Example program | [MiniLang/project-date/examples/study_plan.mini](MiniLang/project-date/examples/study_plan.mini) |
| Supplied base (unchanged) | [MiniLang/week09-start/](MiniLang/week09-start/) |

New code is marked with `// DATE:` comments, mainly in `runtime/mini_runtime.hpp` and `src/lexer.cpp`.

## Setup
You need CMake 3.20+, Ninja and a C++17 compiler (we used MSYS2 UCRT64 g++ on Windows). Python 3.8+ is only needed for the test runner.

On Windows, put the compiler's folder on PATH first, otherwise compiled programs can't find their DLLs (exit code 3221225785):
```powershell
$env:Path = "C:\msys64\ucrt64\bin;" + $env:Path
```

## Build
```powershell
cd MiniLang/project-date
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

## Run
```powershell
./build/minic.exe run examples/study_plan.mini
```
Other commands: `tokens`, `ast`, `lower`, `check`, `cpp`. See the run guide for what each one shows.

## Run the tests
```powershell
python CHECK_PROJECT.py --mode solution --compiler ./build/minic.exe
```
Expected: `PASS: 23/23`. This is 14 original checks showing the shared core still works, 8 checks for our six cases, and 1 extra range check. If the runner says "changed fixture", git has converted the `.mini` files to CRLF line endings. See the run guide.

## Team
<!-- TODO: fill in -->
| Member | Contributions |
|---|---|
| Sara Dietsch | TODO |
| Julia Durfee | TODO |
