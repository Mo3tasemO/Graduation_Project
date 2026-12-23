from datetime import datetime, timezone
import secrets

from fastapi.testclient import TestClient

from app.config import Settings
from app.main import create_app
from app.models import User
from app.security import create_access_token, hash_password

BASE = "/api/v1/calibration"


def make_client(tmp_path):
    settings = Settings(
        _env_file=None,
        jwt_secret_key=secrets.token_urlsafe(48),
        database_url=f"sqlite:///{tmp_path / 'calibration-test.db'}",
    )
    return settings, TestClient(create_app(settings))


def create_user(client, settings, email):
    with client.app.state.session_factory() as session:
        user = User(
            name=email.split("@")[0],
            email=email,
            password_hash=hash_password("StrongPass1!"),
            email_verified_at=datetime.now(timezone.utc),
        )
        session.add(user)
        session.commit()
        session.refresh(user)
        token = create_access_token(user.id, settings)
    return {"Authorization": f"Bearer {token}"}


def eeg(frames=500, channels=8, offset=0):
    """Fake headset data: 2 s at 250 Hz, including negative and extreme 24-bit counts."""
    data = [[(offset + c * 1000 + i) * (-1 if i % 2 else 1) for i in range(frames)] for c in range(channels)]
    data[0][0] = -(1 << 23)
    data[0][1] = (1 << 23) - 1
    return data


def test_calibration_requires_sign_in(tmp_path):
    _settings, client = make_client(tmp_path)
    with client:
        assert client.get(f"{BASE}/status").status_code == 401
        assert client.post(f"{BASE}/sessions", json={}).status_code == 401


def test_full_calibration_flow_with_default_words(tmp_path):
    settings, client = make_client(tmp_path)
    with client:
        user = create_user(client, settings, "menna@example.com")
        status = client.get(f"{BASE}/status", headers=user).json()
        assert status == {
            "calibrated": False,
            "last_completed_at": None,
            "last_completed_session_id": None,
            "active_session_id": None,
        }

        started = client.post(f"{BASE}/sessions", headers=user, json={"device_name": "MindSpeak_Device"})
        assert started.status_code == 201
        body = started.json()
        session_id = body["id"]
        assert body["words"] == ["HELP", "WATER", "YES", "NO", "THANKS"]
        assert body["sample_rate_hz"] == 250 and body["channel_count"] == 8
        assert body["total_samples"] == 5 and body["recorded_samples"] == 0
        assert body["next_prompt"] == {"word": "HELP", "repetition": 1}
        assert client.get(f"{BASE}/status", headers=user).json()["active_session_id"] == session_id

        # Completing too early is refused and says what is missing.
        early = client.post(f"{BASE}/sessions/{session_id}/complete", headers=user)
        assert early.status_code == 409
        assert "HELP" in early.json()["detail"]

        for word in ["HELP", "WATER", "YES", "NO", "THANKS"]:
            response = client.post(
                f"{BASE}/sessions/{session_id}/samples",
                headers=user,
                json={"word": word.lower(), "channels": eeg()},
            )
            assert response.status_code == 201, response.text
        body = response.json()
        assert body["recorded_samples"] == 5 and body["next_prompt"] is None
        assert body["samples"][0]["duration_seconds"] == 2.0

        # The raw data comes back exactly as it was sent.
        sample_id = body["samples"][0]["id"]
        sample = client.get(f"{BASE}/sessions/{session_id}/samples/{sample_id}", headers=user).json()
        assert sample["channels"] == eeg()
        assert sample["word"] == "HELP" and sample["sample_rate_hz"] == 250

        done = client.post(f"{BASE}/sessions/{session_id}/complete", headers=user)
        assert done.status_code == 200
        assert done.json()["status"] == "completed"
        status = client.get(f"{BASE}/status", headers=user).json()
        assert status["calibrated"] is True
        assert status["last_completed_session_id"] == session_id
        assert status["active_session_id"] is None

        # A completed session no longer accepts samples.
        late = client.post(
            f"{BASE}/sessions/{session_id}/samples", headers=user, json={"word": "HELP", "channels": eeg()}
        )
        assert late.status_code == 409


def test_repetitions_rerecording_and_validation(tmp_path):
    settings, client = make_client(tmp_path)
    with client:
        user = create_user(client, settings, "reps@example.com")
        session_id = client.post(
            f"{BASE}/sessions",
            headers=user,
            json={"words": ["help", "Water"], "samples_per_word": 2, "channel_count": 2},
        ).json()["id"]
        url = f"{BASE}/sessions/{session_id}/samples"

        first = client.post(url, headers=user, json={"word": "HELP", "channels": eeg(channels=2)}).json()
        assert first["next_prompt"] == {"word": "WATER", "repetition": 1}
        second = client.post(url, headers=user, json={"word": "HELP", "channels": eeg(channels=2)}).json()
        assert [s["repetition"] for s in second["samples"]] == [1, 2]
        assert client.post(url, headers=user, json={"word": "HELP", "channels": eeg(channels=2)}).status_code == 409

        # Redo repetition 1: it replaces the old one instead of adding a new sample.
        redo = client.post(
            url, headers=user, json={"word": "HELP", "repetition": 1, "channels": eeg(channels=2, offset=7)}
        ).json()
        assert redo["recorded_samples"] == 2 and len(redo["samples"]) == 2

        bad_requests = [
            {"word": "PIZZA", "channels": eeg(channels=2)},  # not in this session
            {"word": "HELP", "channels": eeg(channels=3)},  # wrong channel count
            {"word": "HELP", "channels": eeg(frames=50, channels=2)},  # too short
            {"word": "HELP", "channels": eeg(frames=2600, channels=2)},  # too long
            {"word": "HELP", "channels": [[1] * 500, [1] * 499]},  # uneven channels
            {"word": "HELP", "channels": [[1 << 23] * 500, [0] * 500]},  # not a 24-bit value
            {"word": "HELP", "repetition": 3, "channels": eeg(channels=2)},  # repetition too high
        ]
        for payload in bad_requests:
            assert client.post(url, headers=user, json=payload).status_code == 422, payload

        assert client.post(f"{BASE}/sessions", headers=user, json={"words": ["YES", "yes"]}).status_code == 422
        assert client.post(f"{BASE}/sessions", headers=user, json={"words": []}).status_code == 422


def test_new_session_cancels_unfinished_one_and_users_are_isolated(tmp_path):
    settings, client = make_client(tmp_path)
    with client:
        first = create_user(client, settings, "first@example.com")
        second = create_user(client, settings, "second@example.com")
        old_id = client.post(f"{BASE}/sessions", headers=first, json={}).json()["id"]
        new_id = client.post(f"{BASE}/sessions", headers=first, json={}).json()["id"]
        assert client.get(f"{BASE}/sessions/{old_id}", headers=first).json()["status"] == "cancelled"
        assert client.get(f"{BASE}/status", headers=first).json()["active_session_id"] == new_id
        assert [s["id"] for s in client.get(f"{BASE}/sessions", headers=first).json()] == [new_id, old_id]

        # Another user can neither see nor change these sessions.
        assert client.get(f"{BASE}/sessions", headers=second).json() == []
        assert client.get(f"{BASE}/sessions/{new_id}", headers=second).status_code == 404
        assert client.post(
            f"{BASE}/sessions/{new_id}/samples", headers=second, json={"word": "HELP", "channels": eeg()}
        ).status_code == 404
        assert client.delete(f"{BASE}/sessions/{new_id}", headers=second).status_code == 404

        sample = client.post(
            f"{BASE}/sessions/{new_id}/samples", headers=first, json={"word": "HELP", "channels": eeg()}
        ).json()["samples"][0]
        assert client.get(f"{BASE}/sessions/{new_id}/samples/{sample['id']}", headers=second).status_code == 404

        cancelled = client.post(f"{BASE}/sessions/{new_id}/cancel", headers=first)
        assert cancelled.json()["status"] == "cancelled"
        assert client.post(f"{BASE}/sessions/{new_id}/cancel", headers=first).status_code == 409

        assert client.delete(f"{BASE}/sessions/{new_id}", headers=first).status_code == 200
        assert client.get(f"{BASE}/sessions/{new_id}", headers=first).status_code == 404
        assert client.get(f"{BASE}/sessions/{new_id}/samples/{sample['id']}", headers=first).status_code == 404
        response = client.get(f"{BASE}/status", headers=first)
        assert response.headers["Cache-Control"] == "no-store"


def test_simulated_sessions_never_count_and_dropped_frames_are_kept(tmp_path):
    settings, client = make_client(tmp_path)
    with client:
        user = create_user(client, settings, "sim@example.com")
        started = client.post(
            f"{BASE}/sessions",
            headers=user,
            json={"words": ["HELP"], "signal_source": "simulated"},
        ).json()
        assert started["signal_source"] == "simulated"
        recorded = client.post(
            f"{BASE}/sessions/{started['id']}/samples",
            headers=user,
            json={"word": "HELP", "channels": eeg(), "dropped_frames": 3},
        ).json()
        assert recorded["samples"][0]["dropped_frames"] == 3
        assert client.post(f"{BASE}/sessions/{started['id']}/complete", headers=user).status_code == 200
        # Completed, but with test data: the user still needs a real calibration.
        assert client.get(f"{BASE}/status", headers=user).json()["calibrated"] is False

        real = client.post(
            f"{BASE}/sessions", headers=user, json={"words": ["HELP"], "device_name": "MindSpeak_Device"}
        ).json()
        assert real["signal_source"] == "headset"
        client.post(f"{BASE}/sessions/{real['id']}/samples", headers=user, json={"word": "HELP", "channels": eeg()})
        client.post(f"{BASE}/sessions/{real['id']}/complete", headers=user)
        status = client.get(f"{BASE}/status", headers=user).json()
        assert status["calibrated"] is True and status["last_completed_session_id"] == real["id"]

        assert client.post(f"{BASE}/sessions", headers=user, json={"signal_source": "guess"}).status_code == 422
        assert client.post(
            f"{BASE}/sessions/{real['id']}/samples",
            headers=user,
            json={"word": "HELP", "channels": eeg(), "dropped_frames": -1},
        ).status_code in (409, 422)


def test_older_calibration_tables_get_the_new_columns(tmp_path):
    import sqlite3

    database = tmp_path / "old.db"
    connection = sqlite3.connect(database)
    connection.executescript(
        """
        CREATE TABLE calibration_sessions (
            id INTEGER PRIMARY KEY, user_id INTEGER NOT NULL, status VARCHAR(16) NOT NULL,
            words_json TEXT NOT NULL, samples_per_word INTEGER NOT NULL, sample_rate_hz INTEGER NOT NULL,
            channel_count INTEGER NOT NULL, device_name VARCHAR(80), created_at DATETIME NOT NULL,
            completed_at DATETIME);
        CREATE TABLE calibration_samples (
            id INTEGER PRIMARY KEY, session_id INTEGER NOT NULL, word VARCHAR(40) NOT NULL,
            repetition INTEGER NOT NULL, channel_count INTEGER NOT NULL, frame_count INTEGER NOT NULL,
            data BLOB NOT NULL, created_at DATETIME NOT NULL);
        INSERT INTO calibration_sessions VALUES (1, 1, 'completed', '["HELP"]', 1, 250, 8, NULL, '2026-12-23', '2026-12-23');
        """
    )
    connection.commit()
    connection.close()

    from app.database import create_database_engine, initialize_database

    initialize_database(create_database_engine(f"sqlite:///{database}"))
    connection = sqlite3.connect(database)
    assert connection.execute("SELECT signal_source FROM calibration_sessions").fetchone() == ("headset",)
    columns = {row[1] for row in connection.execute("PRAGMA table_info(calibration_samples)")}
    assert "dropped_frames" in columns
    connection.close()
