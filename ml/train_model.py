from __future__ import annotations

import json
import os
import random
import subprocess
import sys
import tempfile
from dataclasses import dataclass
from typing import Any, Dict, List, Tuple

import joblib
import pandas as pd
from sklearn.tree import DecisionTreeRegressor

from .features import FEATURE_KEYS, extract_features, features_to_vector


PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
COMPILER_DIR = os.path.join(PROJECT_ROOT, "compiler")
MODEL_DIR = os.path.join(PROJECT_ROOT, "data")


def _compiler_exe_path() -> str:
    # Windows build from this project uses .exe
    exe = os.path.join(COMPILER_DIR, "compiler_main.exe")
    if os.path.exists(exe):
        return exe
    # Linux/macOS fallback (not expected on your machine)
    exe2 = os.path.join(COMPILER_DIR, "compiler_main")
    if os.path.exists(exe2):
        return exe2
    return exe  # default


def _ensure_compiler_built() -> str:
    exe = _compiler_exe_path()
    if os.path.exists(exe):
        return exe

    gcc = "gcc"
    sources = [
        os.path.join(COMPILER_DIR, "compiler_main.c"),
        os.path.join(COMPILER_DIR, "lexer.c"),
        os.path.join(COMPILER_DIR, "parser.c"),
        os.path.join(COMPILER_DIR, "tac.c"),
        os.path.join(COMPILER_DIR, "analyzer.c"),
        os.path.join(COMPILER_DIR, "ast.c"),
    ]
    for s in sources:
        if not os.path.exists(s):
            raise FileNotFoundError(f"Missing C source: {s}")

    os.makedirs(COMPILER_DIR, exist_ok=True)

    out_exe = exe
    cmd = [
        gcc,
        "-std=c11",
        "-O2",
        "-I",
        COMPILER_DIR,
        *sources,
        "-o",
        out_exe,
    ]
    print("Building C compiler:", " ".join(cmd))
    subprocess.run(cmd, check=True)
    return exe


def _run_compiler_on_code(compiler_exe: str, code: str) -> Dict[str, Any]:
    with tempfile.TemporaryDirectory() as td:
        in_path = os.path.join(td, "input.c")
        out_path = os.path.join(td, "analysis.json")
        with open(in_path, "w", encoding="ascii", errors="ignore") as f:
            f.write(code)
        subprocess.run([compiler_exe, in_path, out_path], check=True, capture_output=True)
        with open(out_path, "r", encoding="utf-8") as f:
            return json.load(f)


def _heuristic_score(analysis: Dict[str, Any]) -> float:
    m = analysis.get("metrics", {}) or {}
    # Base score 0..100; penalize errors/issues and complexity.
    score = 100.0
    score -= 20.0 * float(m.get("num_lexical_errors", 0) or 0)
    score -= 30.0 * float(m.get("num_syntax_errors", 0) or 0)
    score -= 10.0 * float(m.get("num_undeclared_issues", 0) or 0)
    score -= 5.0 * float(m.get("num_unused_issues", 0) or 0)
    score -= 10.0 * float(m.get("num_dead_code_issues", 0) or 0)
    score -= 8.0 * float(m.get("num_redundant_assign_issues", 0) or 0)
    score -= 2.0 * float(m.get("num_binops", 0) or 0)
    score -= 0.5 * float(m.get("num_statements", 0) or 0)
    # Clamp
    score = max(0.0, min(100.0, score))
    return float(score)


def _expr(depth: int, vars_in_scope: List[str]) -> str:
    """
    Generate an expression string for the subset grammar.
    `depth` controls approximate number of binary operators.
    """
    if depth <= 0:
        if vars_in_scope and random.random() < 0.7:
            return random.choice(vars_in_scope)
        return str(random.randint(0, 9))

    left = _expr(depth - 1, vars_in_scope)
    right = _expr(depth - 1, vars_in_scope)
    op = random.choice(["+", "-", "*", "/"])
    # Parentheses keep it simple and reduce precedence surprises.
    return f"({left} {op} {right})"


def _program_clean() -> str:
    x = "x"
    a = _expr(2, [x])
    b = _expr(1, [x])
    return f"int {x} = {a};\n{x} = {b};\nreturn {x};\n"


def _program_unused() -> str:
    x = "x"
    y = "y"
    a = _expr(1, [x])
    return f"int {x} = {a};\nint {y} = 5;\nreturn {x};\n"


def _program_undeclared() -> str:
    x = "x"
    y = "y"
    a = _expr(1, [x])
    return f"int {x} = 1;\n{y} = ({a} + 2);\nreturn {x};\n"


def _program_dead_code() -> str:
    x = "x"
    return f"int {x} = 1;\nreturn {x};\n{x} = 2;\n{x} = 3;\n"


def _program_redundant_assign() -> str:
    x = "x"
    return f"int {x} = 1;\n{x} = 2;\n{x} = 3;\nreturn {x};\n"


def _program_syntax_error() -> str:
    # Missing expression after '='.
    return "int x = ;\nreturn 0;\n"


def _program_lex_error() -> str:
    # Unsupported character '@' triggers lexical error.
    return "int x = 5 @ 2;\nreturn x;\n"


PROGRAM_GENERATORS = [
    _program_clean,
    _program_unused,
    _program_undeclared,
    _program_dead_code,
    _program_redundant_assign,
    _program_syntax_error,
    _program_lex_error,
]


def _generate_dataset(compiler_exe: str, n_samples: int = 120) -> pd.DataFrame:
    rows: List[Dict[str, Any]] = []
    for i in range(n_samples):
        gen = random.choice(PROGRAM_GENERATORS)
        code = gen()
        analysis = _run_compiler_on_code(compiler_exe, code)
        feats = extract_features(analysis)
        score = _heuristic_score(analysis)
        row = {k: feats[k] for k in FEATURE_KEYS}
        row["score"] = score
        # Keep the raw code for debugging.
        row["code"] = code.replace("\n", "\\n")
        rows.append(row)

    df = pd.DataFrame(rows)
    return df


def train_and_save(n_samples: int = 120, random_seed: int = 0) -> str:
    random.seed(random_seed)
    compiler_exe = _ensure_compiler_built()
    os.makedirs(MODEL_DIR, exist_ok=True)

    dataset_path = os.path.join(PROJECT_ROOT, "ml", "dataset.csv")
    model_path = os.path.join(MODEL_DIR, "model.joblib")

    if os.path.exists(dataset_path):
        try:
            df = pd.read_csv(dataset_path)
            if df.empty:
                df = _generate_dataset(compiler_exe, n_samples=n_samples)
                df.to_csv(dataset_path, index=False)
        except Exception:
            df = _generate_dataset(compiler_exe, n_samples=n_samples)
            df.to_csv(dataset_path, index=False)
    else:
        df = _generate_dataset(compiler_exe, n_samples=n_samples)
        df.to_csv(dataset_path, index=False)

    # Use just numeric columns for training.
    X = df[FEATURE_KEYS].values
    y = df["score"].values

    model = DecisionTreeRegressor(max_depth=6, random_state=random_seed)
    model.fit(X, y)

    joblib.dump(model, model_path)
    print(f"Saved model to: {model_path}")
    return model_path


if __name__ == "__main__":
    ns = 140
    if len(sys.argv) >= 2:
        ns = int(sys.argv[1])
    train_and_save(n_samples=ns, random_seed=42)

