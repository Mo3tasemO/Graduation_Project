"""Calibration API: the app records EEG samples while the user imagines each word.

Flow used by the app:
  1. POST /api/v1/calibration/sessions             start a session (cancels an unfinished one)
  2. POST /api/v1/calibration/sessions/{id}/samples send one sample per word and repetition
     (the response's next_prompt says which word to show next)
  3. POST /api/v1/calibration/sessions/{id}/complete once every sample is recorded
  GET /api/v1/calibration/status tells the app whether the user still needs calibration.
"""

from array import array
from datetime import datetime, timezone
import json
import sys
from typing import Annotated

from fastapi import APIRouter, Depends, HTTPException, status
from sqlalchemy import delete, select
from sqlalchemy.orm import Session

from .calibration_schemas import (
    MAX_SAMPLE_SECONDS,
    MIN_SAMPLE_SECONDS,
    CalibrationMessage,
    CalibrationPrompt,
    CalibrationSampleCreate,
    CalibrationSampleData,
    CalibrationSampleSummary,
    CalibrationSessionCreate,
    CalibrationSessionResponse,
    CalibrationStatus,
)
from .models import CalibrationSample, CalibrationSession, User
from .routes import get_current_user, get_session

router = APIRouter(prefix="/api/v1/calibration", tags=["Calibration"])

IN_PROGRESS = "in_progress"
COMPLETED = "completed"
CANCELLED = "cancelled"
HEADSET = "headset"
SESSION_HISTORY_LIMIT = 50


def _encode(channels: list[list[int]]) -> bytes:
    values = array("i", (value for channel in channels for value in channel))
    if sys.byteorder != "little":
        values.byteswap()
    return values.tobytes()


def _decode(data: bytes, channel_count: int, frame_count: int) -> list[list[int]]:
    values = array("i")
    values.frombytes(data)
    if sys.byteorder != "little":
        values.byteswap()
    return [
        values[index * frame_count:(index + 1) * frame_count].tolist()
        for index in range(channel_count)
    ]


def _samples(session: Session, calibration: CalibrationSession) -> list[CalibrationSample]:
    return list(
        session.scalars(
            select(CalibrationSample)
            .where(CalibrationSample.session_id == calibration.id)
            .order_by(CalibrationSample.id)
        )
    )


def _summary(sample: CalibrationSample, sample_rate_hz: int) -> CalibrationSampleSummary:
    return CalibrationSampleSummary(
        id=sample.id,
        word=sample.word,
        repetition=sample.repetition,
        channel_count=sample.channel_count,
        frame_count=sample.frame_count,
        dropped_frames=sample.dropped_frames,
        duration_seconds=round(sample.frame_count / sample_rate_hz, 3),
        created_at=sample.created_at,
    )


def _next_prompt(
    words: list[str], samples_per_word: int, recorded: set[tuple[str, int]]
) -> CalibrationPrompt | None:
    # Go through every word once, then start the next round of repetitions.
    for repetition in range(1, samples_per_word + 1):
        for word in words:
            if (word, repetition) not in recorded:
                return CalibrationPrompt(word=word, repetition=repetition)
    return None


def _response(session: Session, calibration: CalibrationSession) -> CalibrationSessionResponse:
    words = json.loads(calibration.words_json)
    samples = _samples(session, calibration)
    recorded = {(sample.word, sample.repetition) for sample in samples}
    return CalibrationSessionResponse(
        id=calibration.id,
        status=calibration.status,
        words=words,
        samples_per_word=calibration.samples_per_word,
        sample_rate_hz=calibration.sample_rate_hz,
        channel_count=calibration.channel_count,
        device_name=calibration.device_name,
        signal_source=calibration.signal_source,
        created_at=calibration.created_at,
        completed_at=calibration.completed_at,
        recorded_samples=len(recorded),
        total_samples=len(words) * calibration.samples_per_word,
        next_prompt=(
            _next_prompt(words, calibration.samples_per_word, recorded)
            if calibration.status == IN_PROGRESS
            else None
        ),
        samples=[_summary(sample, calibration.sample_rate_hz) for sample in samples],
    )


def _owned_session(session: Session, user: User, session_id: int) -> CalibrationSession:
    calibration = session.scalar(
        select(CalibrationSession).where(
            CalibrationSession.id == session_id, CalibrationSession.user_id == user.id
        )
    )
    if calibration is None:
        raise HTTPException(status_code=404, detail="Calibration session was not found.")
    return calibration


def _require_in_progress(calibration: CalibrationSession) -> None:
    if calibration.status != IN_PROGRESS:
        raise HTTPException(
            status_code=409, detail=f"This calibration session is already {calibration.status}."
        )


@router.get("/status", response_model=CalibrationStatus)
def calibration_status(
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> CalibrationStatus:
    last_completed = session.scalar(
        select(CalibrationSession)
        .where(
            CalibrationSession.user_id == user.id,
            CalibrationSession.status == COMPLETED,
            # Test data from the simulated source never counts as a real calibration.
            CalibrationSession.signal_source == HEADSET,
        )
        .order_by(CalibrationSession.completed_at.desc(), CalibrationSession.id.desc())
        .limit(1)
    )
    active_id = session.scalar(
        select(CalibrationSession.id)
        .where(CalibrationSession.user_id == user.id, CalibrationSession.status == IN_PROGRESS)
        .order_by(CalibrationSession.id.desc())
        .limit(1)
    )
    return CalibrationStatus(
        calibrated=last_completed is not None,
        last_completed_at=last_completed.completed_at if last_completed else None,
        last_completed_session_id=last_completed.id if last_completed else None,
        active_session_id=active_id,
    )


@router.post(
    "/sessions", response_model=CalibrationSessionResponse, status_code=status.HTTP_201_CREATED
)
def start_session(
    payload: CalibrationSessionCreate,
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> CalibrationSessionResponse:
    for unfinished in session.scalars(
        select(CalibrationSession).where(
            CalibrationSession.user_id == user.id, CalibrationSession.status == IN_PROGRESS
        )
    ):
        unfinished.status = CANCELLED
    calibration = CalibrationSession(
        user_id=user.id,
        status=IN_PROGRESS,
        words_json=json.dumps(payload.words),
        samples_per_word=payload.samples_per_word,
        sample_rate_hz=payload.sample_rate_hz,
        channel_count=payload.channel_count,
        device_name=payload.device_name,
        signal_source=payload.signal_source,
    )
    session.add(calibration)
    session.flush()
    # Keep a bounded history; old sessions and their samples are removed together.
    stale_ids = session.scalars(
        select(CalibrationSession.id)
        .where(CalibrationSession.user_id == user.id)
        .order_by(CalibrationSession.id.desc())
        .offset(SESSION_HISTORY_LIMIT)
    ).all()
    if stale_ids:
        session.execute(delete(CalibrationSample).where(CalibrationSample.session_id.in_(stale_ids)))
        session.execute(delete(CalibrationSession).where(CalibrationSession.id.in_(stale_ids)))
    session.commit()
    session.refresh(calibration)
    return _response(session, calibration)


@router.get("/sessions", response_model=list[CalibrationSessionResponse])
def list_sessions(
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> list[CalibrationSessionResponse]:
    sessions = session.scalars(
        select(CalibrationSession)
        .where(CalibrationSession.user_id == user.id)
        .order_by(CalibrationSession.created_at.desc(), CalibrationSession.id.desc())
    )
    return [_response(session, calibration) for calibration in sessions]


@router.get("/sessions/{session_id}", response_model=CalibrationSessionResponse)
def get_calibration_session(
    session_id: int,
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> CalibrationSessionResponse:
    return _response(session, _owned_session(session, user, session_id))


@router.post(
    "/sessions/{session_id}/samples",
    response_model=CalibrationSessionResponse,
    status_code=status.HTTP_201_CREATED,
)
def record_sample(
    session_id: int,
    payload: CalibrationSampleCreate,
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> CalibrationSessionResponse:
    calibration = _owned_session(session, user, session_id)
    _require_in_progress(calibration)
    words = json.loads(calibration.words_json)
    if payload.word not in words:
        raise HTTPException(status_code=422, detail="That word is not part of this session.")
    if len(payload.channels) != calibration.channel_count:
        raise HTTPException(
            status_code=422,
            detail=f"Expected {calibration.channel_count} channels, got {len(payload.channels)}.",
        )
    frame_count = len(payload.channels[0])
    min_frames = int(calibration.sample_rate_hz * MIN_SAMPLE_SECONDS)
    max_frames = calibration.sample_rate_hz * MAX_SAMPLE_SECONDS
    if not min_frames <= frame_count <= max_frames:
        raise HTTPException(
            status_code=422,
            detail=(
                f"A sample must be {MIN_SAMPLE_SECONDS}-{MAX_SAMPLE_SECONDS} seconds "
                f"({min_frames}-{max_frames} readings per channel)."
            ),
        )

    existing = {
        sample.repetition: sample
        for sample in session.scalars(
            select(CalibrationSample).where(
                CalibrationSample.session_id == calibration.id,
                CalibrationSample.word == payload.word,
            )
        )
    }
    repetition = payload.repetition
    if repetition is None:
        missing = [
            number for number in range(1, calibration.samples_per_word + 1) if number not in existing
        ]
        if not missing:
            raise HTTPException(
                status_code=409,
                detail="Every repetition of this word is recorded. Send a repetition number to redo one.",
            )
        repetition = missing[0]
    elif repetition > calibration.samples_per_word:
        raise HTTPException(
            status_code=422,
            detail=f"Repetition must be between 1 and {calibration.samples_per_word}.",
        )

    # Recording the same word and repetition again replaces the earlier sample.
    if repetition in existing:
        session.delete(existing[repetition])
        session.flush()
    session.add(
        CalibrationSample(
            session_id=calibration.id,
            word=payload.word,
            repetition=repetition,
            channel_count=len(payload.channels),
            frame_count=frame_count,
            dropped_frames=payload.dropped_frames,
            data=_encode(payload.channels),
        )
    )
    session.commit()
    return _response(session, calibration)


@router.get("/sessions/{session_id}/samples/{sample_id}", response_model=CalibrationSampleData)
def get_sample(
    session_id: int,
    sample_id: int,
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> CalibrationSampleData:
    calibration = _owned_session(session, user, session_id)
    sample = session.scalar(
        select(CalibrationSample).where(
            CalibrationSample.id == sample_id, CalibrationSample.session_id == calibration.id
        )
    )
    if sample is None:
        raise HTTPException(status_code=404, detail="Calibration sample was not found.")
    summary = _summary(sample, calibration.sample_rate_hz)
    return CalibrationSampleData(
        **summary.model_dump(),
        sample_rate_hz=calibration.sample_rate_hz,
        channels=_decode(sample.data, sample.channel_count, sample.frame_count),
    )


@router.post("/sessions/{session_id}/complete", response_model=CalibrationSessionResponse)
def complete_session(
    session_id: int,
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> CalibrationSessionResponse:
    calibration = _owned_session(session, user, session_id)
    _require_in_progress(calibration)
    progress = _response(session, calibration)
    if progress.next_prompt is not None:
        raise HTTPException(
            status_code=409,
            detail=(
                f"{progress.total_samples - progress.recorded_samples} samples are still missing. "
                f"Next: {progress.next_prompt.word} (repetition {progress.next_prompt.repetition})."
            ),
        )
    calibration.status = COMPLETED
    calibration.completed_at = datetime.now(timezone.utc)
    session.commit()
    return _response(session, calibration)


@router.post("/sessions/{session_id}/cancel", response_model=CalibrationSessionResponse)
def cancel_session(
    session_id: int,
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> CalibrationSessionResponse:
    calibration = _owned_session(session, user, session_id)
    _require_in_progress(calibration)
    calibration.status = CANCELLED
    session.commit()
    return _response(session, calibration)


@router.delete("/sessions/{session_id}", response_model=CalibrationMessage)
def delete_session(
    session_id: int,
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> CalibrationMessage:
    calibration = _owned_session(session, user, session_id)
    session.execute(delete(CalibrationSample).where(CalibrationSample.session_id == calibration.id))
    session.delete(calibration)
    session.commit()
    return CalibrationMessage(message="Calibration session deleted.")
