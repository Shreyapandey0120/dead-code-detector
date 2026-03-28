from __future__ import annotations

from typing import Any, Dict, List


FEATURE_KEYS: List[str] = [
    "num_lexical_errors",
    "num_syntax_errors",
    "num_undeclared_issues",
    "num_unused_issues",
    "num_dead_code_issues",
    "num_redundant_assign_issues",
    "num_tac_lines",
    "num_statements",
    "num_binops",
]


def extract_features(analysis: Dict[str, Any]) -> Dict[str, float]:
    """
    Extract numeric features from compiler JSON output.
    The compiler populates these values under `analysis["metrics"]`.
    """
    metrics = analysis.get("metrics", {}) or {}
    feats: Dict[str, float] = {}
    for k in FEATURE_KEYS:
        v = metrics.get(k, 0)
        try:
            feats[k] = float(v)
        except (TypeError, ValueError):
            feats[k] = 0.0
    return feats


def features_to_vector(features: Dict[str, float]) -> List[float]:
    return [float(features.get(k, 0.0)) for k in FEATURE_KEYS]


def summarize_issues(analysis: Dict[str, Any]) -> Dict[str, int]:
    """
    Summarize issue counts by category using the compiler's numeric metrics.
    """
    metrics = analysis.get("metrics", {}) or {}
    return {
        "UNDECLARED": int(metrics.get("num_undeclared_issues", 0) or 0),
        "UNUSED": int(metrics.get("num_unused_issues", 0) or 0),
        "DEAD_CODE": int(metrics.get("num_dead_code_issues", 0) or 0),
        "REDUNDANT_ASSIGN": int(metrics.get("num_redundant_assign_issues", 0) or 0),
    }

