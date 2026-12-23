"""Where the AI model plugs into the backend.

The app sends a recording to POST /api/v1/eeg/predict. Until the AI teammate's model is
connected, that endpoint answers 503 "model_not_connected", so the app never shows a
made-up word as a real prediction.

To connect the model:
  1. Write a class with a `predict(channels, sample_rate_hz)` method that returns
     `EegPrediction(word=..., confidence=...)` (confidence 0-1, or None).
  2. Pass an instance to `create_app(settings, eeg_predictor=YourModel())` in app/main.py.
"""

from typing import Protocol

from .eeg_schemas import EegPrediction


class EegPredictor(Protocol):
    def predict(self, channels: list[list[float]], sample_rate_hz: int) -> EegPrediction:
        """Classify one recording: one list of readings per channel, in time order."""
        ...


class EegPredictionError(Exception):
    """Raise from a predictor with a message the user can read."""
