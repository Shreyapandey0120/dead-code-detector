# AI-Assisted Compiler Analysis System (Student Project)

## What you have
- A C subset “compiler pipeline” that performs:
  - LEXER (tokens + lexical errors)
  - PARSER (recursive descent + syntax errors) for: `int`, assignments, arithmetic, `return`
  - TAC generation (Three Address Code)
  - SEMANTIC/OPTIMIZATION ISSUE detection:
    - undeclared variables
    - unused variables
    - unreachable code after `return`
    - redundant assignments (overwrites before any read)
- A Python ML stage that:
  - reads `analysis.json` produced by the compiler
  - extracts numeric features
  - trains (or loads) a Decision Tree regression model
  - predicts a code quality score for “before” and “after”
  - outputs a human-readable explanation

## Build the C compiler
From this folder (needs `gcc` / MinGW):
```powershell
gcc -std=c11 -O2 `
  "compiler\compiler_main.c" "compiler\lexer.c" "compiler\parser.c" `
  "compiler\tac.c" "compiler\analyzer.c" "compiler\ast.c" `
  -I "compiler" -o "compiler\compiler_main.exe"
```

## Python setup
```powershell
pip install -r requirements.txt
```

## Run the full system
```powershell
python main.py
```
Paste the original code, type `END` on its own line, paste the improved code, and type `END` again.

