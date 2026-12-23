"""EEG session API used by the app's "Speak with your mind" screens.

  GET    /api/v1/eeg/sessions          the signed-in user's saved sessions, newest first
  POST   /api/v1/eeg/sessions          save a session (saving the same id again updates it)
  GET    /api/v1/eeg/sessions/{id}     one session
  DELETE /api/v1/eeg/sessions/{id}     delete one session
  DELETE /api/v1/eeg/sessions          delete all of the user's sessions
  POST   /api/v1/eeg/predict           ask the AI model which word a recording means
"""

import json
from datetime import timezone
from typing import Annotated

from fastapi import APIRouter, Depends, HTTPException, Query, Request, status
from pydantic import ValidationError
from sqlalchemy import delete, select
from sqlalchemy.orm import Session

from .eeg_ai import EegPredictionError
from .eeg_schemas import (
    EegMessage,
    EegPrediction,
    EegPredictRequest,
    EegSessionResponse,
    EegSessionSave,
)
from .models import EegSession, User
from .routes import get_current_user, get_session

router = APIRouter(prefix="/api/v1/eeg", tags=["EEG sessions"])

SESSION_LIMIT = 100  # same as the app's local storage


def _response(row: EegSession) -> EegSessionResponse:
    started_at = row.started_at
    # SQLite drops the time zone; times are stored in UTC, so say so (the app needs the "Z").
    if started_at.tzinfo is None:
        started_at = started_at.replace(tzinfo=timezone.utc)
    return EegSessionResponse(
        id=row.client_id,
        started_at=started_at,
        duration_ms=row.duration_ms,
        word=row.word,
        confidence=row.confidence,
        signal=json.loads(row.signal_json or "[]"),
        is_demo=row.is_demo,
    )


def _owned(session: Session, user: User, session_id: str) -> EegSession:
    row = session.scalar(
        select(EegSession).where(EegSession.user_id == user.id, EegSession.client_id == session_id)
    )
    if row is None:
        raise HTTPException(status_code=404, detail="EEG session was not found.")
    return row


@router.get("/sessions", response_model=list[EegSessionResponse])
def list_sessions(
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
    limit: int = Query(default=SESSION_LIMIT, ge=1, le=SESSION_LIMIT),
) -> list[EegSessionResponse]:
    rows = session.scalars(
        select(EegSession)
        .where(EegSession.user_id == user.id)
        .order_by(EegSession.started_at.desc(), EegSession.id.desc())
        .limit(limit)
    )
    return [_response(row) for row in rows]


@router.post("/sessions", response_model=EegSessionResponse, status_code=status.HTTP_201_CREATED)
def save_session(
    payload: EegSessionSave,
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> EegSessionResponse:
    row = session.scalar(
        select(EegSession).where(EegSession.user_id == user.id, EegSession.client_id == payload.id)
    )
    if row is None:
        row = EegSession(user_id=user.id, client_id=payload.id)
        session.add(row)
    started_at = payload.started_at
    if started_at.tzinfo is None:
        started_at = started_at.replace(tzinfo=timezone.utc)
    row.started_at = started_at.astimezone(timezone.utc)
    row.duration_ms = payload.duration_ms
    row.word = payload.word
    row.confidence = payload.confidence
    row.signal_json = json.dumps([round(value, 3) for value in payload.signal])
    row.is_demo = payload.is_demo
    session.flush()
    # Keep the newest sessions only, like the app does on the phone.
    stale_ids = session.scalars(
        select(EegSession.id)
        .where(EegSession.user_id == user.id)
        .order_by(EegSession.started_at.desc(), EegSession.id.desc())
        .offset(SESSION_LIMIT)
    ).all()
    if stale_ids:
        session.execute(delete(EegSession).where(EegSession.id.in_(stale_ids)))
    session.commit()
    session.refresh(row)
    return _response(row)


@router.get("/sessions/{session_id}", response_model=EegSessionResponse)
def get_eeg_session(
    session_id: str,
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> EegSessionResponse:
    return _response(_owned(session, user, session_id))


@router.delete("/sessions/{session_id}", response_model=EegMessage)
def delete_eeg_session(
    session_id: str,
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> EegMessage:
    session.delete(_owned(session, user, session_id))
    session.commit()
    return EegMessage(message="EEG session deleted.")


@router.delete("/sessions", response_model=EegMessage)
def clear_eeg_sessions(
    user: Annotated[User, Depends(get_current_user)],
    session: Annotated[Session, Depends(get_session)],
) -> EegMessage:
    session.execute(delete(EegSession).where(EegSession.user_id == user.id))
    session.commit()
    return EegMessage(message="All EEG sessions deleted.")


@router.post("/predict", response_model=EegPrediction)
def predict(
    payload: EegPredictRequest,
    request: Request,
    _user: Annotated[User, Depends(get_current_user)],
) -> EegPrediction:
    predictor = getattr(request.app.state, "eeg_predictor", None)
    if predictor is None:
        raise HTTPException(
            status_code=503,
            detail={
                "code": "model_not_connected",
                "message": "The AI model is not connected to the server yet.",
            },
        )
    try:
        result = predictor.predict(payload.channels, payload.sample_rate_hz)
    except EegPredictionError as error:
        raise HTTPException(
            status_code=422, detail={"code": "prediction_failed", "message": str(error)}
        ) from None
    except Exception:
        raise HTTPException(
            status_code=500,
            detail={"code": "prediction_failed", "message": "The AI model could not analyze this recording."},
        ) from None
    # Re-check what the model returned before passing it to the app.
    try:
        return EegPrediction.model_validate(result, from_attributes=True)
    except ValidationError:
        raise HTTPException(
            status_code=500,
            detail={"code": "prediction_failed", "message": "The AI model returned an invalid result."},
        ) from None
