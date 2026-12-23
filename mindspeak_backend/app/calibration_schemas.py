from datetime import datetime
from typing import Literal

from pydantic import BaseModel, Field, field_validator, model_validator

# Matches the headset firmware: ADS1299, 8 channels, 250 samples per second, 24-bit signed counts.
DEFAULT_WORDS = ["HELP", "WATER", "YES", "NO", "THANKS"]
DEFAULT_SAMPLE_RATE_HZ = 250
DEFAULT_CHANNEL_COUNT = 8
MAX_WORDS = 20
MAX_SAMPLES_PER_WORD = 10
MAX_CHANNELS = 16
MIN_SAMPLE_SECONDS = 0.5
MAX_SAMPLE_SECONDS = 10
ADS1299_MIN_COUNT = -(1 << 23)
ADS1299_MAX_COUNT = (1 << 23) - 1


def _clean_word(value: str) -> str:
    value = " ".join(value.split()).upper()
    if not value:
        raise ValueError("Word must not be empty.")
    if len(value) > 40:
        raise ValueError("Word must be at most 40 characters.")
    return value


class CalibrationSessionCreate(BaseModel):
    words: list[str] = Field(default_factory=lambda: list(DEFAULT_WORDS), min_length=1, max_length=MAX_WORDS)
    samples_per_word: int = Field(default=1, ge=1, le=MAX_SAMPLES_PER_WORD)
    sample_rate_hz: int = Field(default=DEFAULT_SAMPLE_RATE_HZ, ge=100, le=2000)
    channel_count: int = Field(default=DEFAULT_CHANNEL_COUNT, ge=1, le=MAX_CHANNELS)
    device_name: str | None = Field(default=None, max_length=80)
    # "headset": real EEG from the MindSpeak headset. "simulated": made-up test data,
    # which never marks the user as calibrated.
    signal_source: Literal["headset", "simulated"] = "headset"

    @field_validator("words")
    @classmethod
    def clean_words(cls, value: list[str]) -> list[str]:
        cleaned = [_clean_word(word) for word in value]
        if len(set(cleaned)) != len(cleaned):
            raise ValueError("Each word may appear only once.")
        return cleaned

    @field_validator("device_name")
    @classmethod
    def clean_device_name(cls, value: str | None) -> str | None:
        if value is None:
            return None
        value = value.strip()
        return value or None


class CalibrationSampleCreate(BaseModel):
    word: str
    # Leave out to record the next missing repetition of this word.
    repetition: int | None = Field(default=None, ge=1, le=MAX_SAMPLES_PER_WORD)
    # One list per EEG channel, each holding raw ADS1299 counts in time order.
    channels: list[list[int]] = Field(min_length=1, max_length=MAX_CHANNELS)
    # Frames lost between the headset and the phone while recording this sample.
    dropped_frames: int = Field(default=0, ge=0, le=100_000)

    @field_validator("word")
    @classmethod
    def clean_word(cls, value: str) -> str:
        return _clean_word(value)

    @model_validator(mode="after")
    def check_channels(self) -> "CalibrationSampleCreate":
        lengths = {len(channel) for channel in self.channels}
        if len(lengths) != 1:
            raise ValueError("Every channel must have the same number of readings.")
        for channel in self.channels:
            for value in channel:
                if value < ADS1299_MIN_COUNT or value > ADS1299_MAX_COUNT:
                    raise ValueError("Readings must be 24-bit signed values from the headset.")
        return self


class CalibrationSampleSummary(BaseModel):
    id: int
    word: str
    repetition: int
    channel_count: int
    frame_count: int
    dropped_frames: int
    duration_seconds: float
    created_at: datetime


class CalibrationSampleData(CalibrationSampleSummary):
    sample_rate_hz: int
    channels: list[list[int]]


class CalibrationPrompt(BaseModel):
    word: str
    repetition: int


class CalibrationSessionResponse(BaseModel):
    id: int
    status: str
    words: list[str]
    samples_per_word: int
    sample_rate_hz: int
    channel_count: int
    device_name: str | None
    signal_source: str
    created_at: datetime
    completed_at: datetime | None
    recorded_samples: int
    total_samples: int
    next_prompt: CalibrationPrompt | None
    samples: list[CalibrationSampleSummary]


class CalibrationStatus(BaseModel):
    calibrated: bool
    last_completed_at: datetime | None
    last_completed_session_id: int | None
    active_session_id: int | None


class CalibrationMessage(BaseModel):
    message: str
