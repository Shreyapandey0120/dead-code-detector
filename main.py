from __future__ import annotations

import json
import os
import subprocess
import sys
import tempfile
from typing import Any, Dict, Optional, Tuple

from ml.features import summarize_issues
from ml.ml_model import QualityScorer, DEFAULT_MODEL_PATH
from ml.train_model import train_and_save, _compiler_exe_path, _ensure_compiler_built


SENTINEL = "END"


def read_block(prompt: str) -> str:
    print(prompt)
    print(f"Finish input by typing `{SENTINEL}` on its own line.")
    lines = []
    while True:
        line = sys.stdin.readline()
        if line == "":
            break
        line = line.rstrip("\n")
        if line.strip() == SENTINEL:
            break
        lines.append(line)
    return "\n".join(lines).strip() + "\n"


def run_compiler_on_code(compiler_exe: str, code: str) -> Tuple[str, Dict[str, Any]]:
    with tempfile.TemporaryDirectory() as td:
        in_path = os.path.join(td, "input.c")
        out_path = os.path.join(td, "analysis.json")
        with open(in_path, "w", encoding="ascii", errors="ignore") as f:
            f.write(code)

        proc = subprocess.run(
            [compiler_exe, in_path, out_path],
            check=True,
            capture_output=True,
            text=True,
        )
        with open(out_path, "r", encoding="utf-8") as f:
            analysis = json.load(f)
        return proc.stdout, analysis


def generate_explanation(before: Dict[str, Any], after: Dict[str, Any], score_before: float, score_after: float) -> str:
    b = summarize_issues(before)
    a = summarize_issues(after)

    # Also mention errors if present.
    b_metrics = before.get("metrics", {}) or {}
    a_metrics = after.get("metrics", {}) or {}
    b_lex = int(b_metrics.get("num_lexical_errors", 0) or 0)
    b_syn = int(b_metrics.get("num_syntax_errors", 0) or 0)

    improved = score_after > score_before
    reduced_categories = [k for k in b if b[k] > a.get(k, 0)]

    parts = []
    if b_lex > 0 or b_syn > 0:
        parts.append("Your main improvement should focus on fixing lexical/syntax errors first.")
    elif improved:
        if reduced_categories:
            parts.append(
                "Your code quality increased mainly because you reduced: "
                + ", ".join(reduced_categories)
                + "."
            )
        else:
            parts.append("Your code quality increased, likely due to improved structure/complexity.")
    else:
        if reduced_categories:
            parts.append(
                "Even though some issue counts went down, your score decreased; check that complexity or other metrics did not worsen."
            )
        else:
            parts.append("Your code quality score decreased; consider fixing the remaining issues and simplifying expressions.")

    # Concrete before/after snapshot for readability.
    def fmt(cat: str) -> str:
        return f"{cat}: {b.get(cat,0)} -> {a.get(cat,0)}"

    snapshot = ", ".join([fmt("UNDECLARED"), fmt("UNUSED"), fmt("DEAD_CODE"), fmt("REDUNDANT_ASSIGN")])
    parts.append(f"Issue counts (before -> after): {snapshot}.")

    return " ".join(parts)


def ensure_model_loaded() -> QualityScorer:
    scorer = QualityScorer(DEFAULT_MODEL_PATH)
    if not os.path.exists(DEFAULT_MODEL_PATH):
        print("Model not found; training a new one now (this may take a minute).")
        train_and_save(n_samples=140, random_seed=42)
    scorer.load()
    return scorer


def main() -> None:
    compiler_exe = _compiler_exe_path()
    if not os.path.exists(compiler_exe):
        print("Compiler executable not found; building the C compiler now.")
        compiler_exe = _ensure_compiler_built()

    scorer = ensure_model_loaded()

    # User flow
    before_code = read_block("Step 1: Paste the ORIGINAL (before) code:")
    after_code = read_block("Step 4: Paste the IMPROVED (after) code:")

    print("\n========== BEFORE COMPILER ANALYSIS ==========")
    compiler_stdout_before, analysis_before = run_compiler_on_code(compiler_exe, before_code)
    print(compiler_stdout_before)

    score_before = scorer.predict_from_analysis(analysis_before)
    print(f"ML SCORE (before): {score_before:.2f}")

    print("\n========== AFTER COMPILER ANALYSIS ==========")
    compiler_stdout_after, analysis_after = run_compiler_on_code(compiler_exe, after_code)
    print(compiler_stdout_after)

    score_after = scorer.predict_from_analysis(analysis_after)
    print(f"ML SCORE (after):  {score_after:.2f}")

    delta = score_after - score_before
    print("\n========== SCORE COMPARISON ==========")
    print(f"Delta (after - before): {delta:.2f}")

    explanation = generate_explanation(analysis_before, analysis_after, score_before, score_after)
    print("\n========== HUMAN-READABLE EXPLANATION ==========")
    print(explanation)


if __name__ == "__main__":
    main()

