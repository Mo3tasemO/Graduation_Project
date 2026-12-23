import math
from datetime import datetime

from pydantic import BaseModel, Field, field_validator, model_validator

MAX_SESSION_MS = 10 * 60 * 1000  # the app stops a recording after 30 s; allow up to 10 minutes
MAX_STORED_SIGNAL_POINTS = 2000  # the app keeps 400 points for the graph
MAX_PREDICT_SECONDS = 60
MAX_CHANNELS = 16


def _finite(values: list[float]) -> list[float]:
    for value in values:
        if not math.isfinite(value):
            raise ValueError("Signal values must be finite numbers.")
    return values


class EegSessionSave(BaseModel):
    """What the app sends when the user saves a session (the app's EegSession.toJson)."""

    id: str = Field(min_length=1, max_length=64, pattern=r"^[A-Za-z0-9_.:-]+$")
    started_at: datetime
    duration_ms: int = Field(ge=0, le=MAX_SESSION_MS)
    word: str = Field(min_length=1, max_length=40)
    confidence: float | None = Field(default=None, ge=0.0, le=1.0)
    signal: list[float] = Field(default_factory=list, max_length=MAX_STORED_SIGNAL_POINTS)
    is_demo: bool = False

    @field_validator("word")
    @classmethod
    def clean_word(cls, value: str) -> str:
        value = " ".join(value.split())
        if not value:
            raise ValueError("Word must not be empty.")
        return value

    @field_validator("signal")
    @classmethod
    def finite_signal(cls, value: list[float]) -> list[float]:
        return _finite(value)


class EegSessionResponse(BaseModel):
    id: str
    started_at: datetime
    duration_ms: int
    word: str
    confidence: float | None
    signal: list[float]
    is_demo: bool


class EegPredictRequest(BaseModel):
    """A recording to classify: one list of readings per EEG channel."""

    sample_rate_hz: int = Field(default=250, ge=50, le=2000)
    channels: list[list[float]] = Field(min_length=1, max_length=MAX_CHANNELS)

    @model_validator(mode="after")
    def check_channels(self) -> "EegPredictRequest":
        lengths = {len(channel) for channel in self.channels}
        if len(lengths) != 1:
            raise ValueError("Every channel must have the same number of readings.")
        frames = lengths.pop()
        if frames == 0:
            raise ValueError("The recording is empty.")
        if frames > self.sample_rate_hz * MAX_PREDICT_SECONDS:
            raise ValueError(f"A recording can be at most {MAX_PREDICT_SECONDS} seconds long.")
        for channel in self.channels:
            _finite(channel)
        return self


class EegPrediction(BaseModel):
    word: str
    confidence: float | None = Field(default=None, ge=0.0, le=1.0)


class EegMessage(BaseModel):
    message: str
