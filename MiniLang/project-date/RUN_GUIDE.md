# Run guide: Mini with dates

## Requirements
- CMake 3.20 or newer, Ninja, and a C++17 compiler. We used MSYS2 UCRT64 g++ on Windows.
- Python 3.8 or newer (optional, only for the automatic checker).

On Windows, the MSYS2 `bin` folder must be on PATH, both for building and for running `minic`, because the generated programs need its runtime DLLs. PowerShell:
```powershell
$env:Path = "C:\msys64\ucrt64\bin;" + $env:Path
```
If you skip this, `minic run` fails with exit code 3221225785 (a missing DLL).

## Build
From this folder (`project-date`):
```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```
This creates `build/minic.exe` (`build/minic` on macOS/Linux).

## Run a program
```powershell
./build/minic.exe run inputs/case2_date_ordinary.mini
```

| Command | What it does |
|---|---|
| `tokens <file>` | shows the lexer's tokens (date literals appear as `DATE`) |
| `ast <file>` | shows the parsed syntax tree (`(date 2024-03-10)`) |
| `lower <file>` | shows the tree after `for` loops are rewritten |
| `check <file>` | runs everything up to name resolution; silent on success |
| `cpp <file>` | prints the generated C++ |
| `run <file>` | generates C++, compiles it with the host compiler and runs it |

## Writing dates
```
var start = @2024-02-28;   // a date literal: @YYYY-MM-DD
print start + 1;           // 2024-02-29
print @2025-01-01 - start; // 308 (days between)
print start < @2024-03-01; // true
```

## Run all tests
```powershell
python CHECK_PROJECT.py --mode solution --compiler ./build/minic.exe
```
Expected: `PASS: 25/25 checks match the solution contract.` These are the 14 original week 9 checks (regression of the shared core), 7 checks over our six test cases `inputs/case1…case6` (cases 1, 3, 5 use only the core language; 2, 4, 6 use dates), and 4 extra date checks (`inputs/extra_*.mini`: year end, adding two dates, out of range).

To save a detailed report:
```powershell
python CHECK_PROJECT.py --mode solution --compiler ./build/minic.exe --json-report evidence/solution_report.json
```

**Note:** the checker compares input files byte for byte. If git converts the `.mini` files to Windows line endings (CRLF), it stops with "changed fixture". Convert them back to LF (in VS Code: click "CRLF" in the status bar, choose LF, save), or run `git config core.autocrlf false` before cloning.

## Evidence
`evidence/` holds saved outputs from our test runs:
- `solution_new_compiler.txt`: the checker output (25/25)
- `date_change.diff`: every line changed compared with the supplied week 9 code
- `solution_report.json`: the same run with full stdout and stderr of each check
- `case2_trace.txt`: tokens, ast, lower, cpp and run for case 2, plus the unchanged week 9 compiler rejecting it
- `case6_trace.txt`: the lexer rejecting case 6
- `core_cases_old_vs_new.txt`: core cases 1, 3, 5 on the week 9 compiler and on ours, with identical output
