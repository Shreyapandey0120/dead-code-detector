from __future__ import annotations

import os
from typing import Any, Dict, Optional

import joblib

from .features import FEATURE_KEYS, extract_features, features_to_vector


PROJECT_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_MODEL_PATH = os.path.join(PROJECT_ROOT, "data", "model.joblib")


class QualityScorer:
    def __init__(self, model_path: str = DEFAULT_MODEL_PATH):
        self.model_path = model_path
        self._model = None

    def load(self) -> None:
        if not os.path.exists(self.model_path):
            raise FileNotFoundError(f"Model not found: {self.model_path}")
        self._model = joblib.load(self.model_path)

    def predict_from_analysis(self, analysis: Dict[str, Any]) -> float:
        if self._model is None:
            self.load()
        feats = extract_features(analysis)
        x = [features_to_vector(feats)]
        pred = self._model.predict(x)[0]
        return float(pred)

    def model_is_loaded(self) -> bool:
        return self._model is not None

