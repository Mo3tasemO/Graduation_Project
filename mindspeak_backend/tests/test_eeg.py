from datetime import datetime, timezone
import secrets

from fastapi.testclient import TestClient

from app.config import Settings
from app.eeg_ai import EegPredictionError
from app.eeg_schemas import EegPrediction
from app.main import create_app
from app.models import User
from app.security import create_access_token, hash_password

BASE = "/api/v1/eeg"


def make_client(tmp_path, predictor=None):
    settings = Settings(
        _env_file=None,
        jwt_secret_key=secrets.token_urlsafe(48),
        database_url=f"sqlite:///{tmp_path / 'eeg-test.db'}",
    )
    return settings, TestClient(create_app(settings, eeg_predictor=predictor))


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


def session_json(session_id="1798065000000000", word="HELP", started="2026-12-24T00:40:00Z", **extra):
    """The same shape as the app's EegSession.toJson()."""
    return {
        "id": session_id,
        "started_at": started,
        "duration_ms": 8250,
        "word": word,
        "confidence": 0.87,
        "signal": [0.125, -0.5, 0.75],
        "is_demo": True,
        **extra,
    }


def test_sessions_need_sign_in(tmp_path):
    _settings, client = make_client(tmp_path)
    with client:
        assert client.get(f"{BASE}/sessions").status_code == 401
        assert client.post(f"{BASE}/sessions", json=session_json()).status_code == 401
        assert client.post(f"{BASE}/predict", json={"channels": [[1.0]]}).status_code == 401


def test_save_list_update_delete_sessions_per_user(tmp_path):
    settings, client = make_client(tmp_path)
    with client:
        menna = create_user(client, settings, "menna@example.com")
        other = create_user(client, settings, "other@example.com")

        saved = client.post(f"{BASE}/sessions", headers=menna, json=session_json())
        assert saved.status_code == 201
        body = saved.json()
        assert body["id"] == "1798065000000000" and body["word"] == "HELP"
        assert body["started_at"] == "2026-12-24T00:40:00Z"
        assert body["duration_ms"] == 8250 and body["confidence"] == 0.87
        assert body["signal"] == [0.125, -0.5, 0.75] and body["is_demo"] is True
        # A time with another offset is stored as the same moment in UTC.
        shifted = client.post(
            f"{BASE}/sessions", headers=menna, json=session_json("tz", started="2026-12-24T02:40:00+02:00")
        ).json()
        assert shifted["started_at"] == "2026-12-24T00:40:00Z"
        client.delete(f"{BASE}/sessions/tz", headers=menna)
        client.post(
            f"{BASE}/sessions",
            headers=menna,
            json=session_json("2", word="WATER", started="2026-12-24T01:00:00Z", confidence=None),
        )

        listed = client.get(f"{BASE}/sessions", headers=menna).json()
        assert [item["id"] for item in listed] == ["2", "1798065000000000"]  # newest first
        assert listed[0]["confidence"] is None

        # Saving the same id again updates it instead of making a copy.
        client.post(f"{BASE}/sessions", headers=menna, json=session_json(word="YES"))
        listed = client.get(f"{BASE}/sessions", headers=menna).json()
        assert len(listed) == 2
        assert client.get(f"{BASE}/sessions/1798065000000000", headers=menna).json()["word"] == "YES"

        # Another user sees nothing and cannot touch these sessions.
        assert client.get(f"{BASE}/sessions", headers=other).json() == []
        assert client.get(f"{BASE}/sessions/2", headers=other).status_code == 404
        assert client.delete(f"{BASE}/sessions/2", headers=other).status_code == 404
        # The same id from another user is a separate session.
        assert client.post(f"{BASE}/sessions", headers=other, json=session_json("2")).status_code == 201
        assert client.get(f"{BASE}/sessions/2", headers=menna).json()["word"] == "WATER"

        assert client.delete(f"{BASE}/sessions/2", headers=menna).status_code == 200
        assert client.get(f"{BASE}/sessions/2", headers=menna).status_code == 404
        assert client.delete(f"{BASE}/sessions", headers=menna).status_code == 200
        assert client.get(f"{BASE}/sessions", headers=menna).json() == []
        assert client.get(f"{BASE}/sessions", headers=other).json() != []
        assert client.get(f"{BASE}/sessions", headers=menna).headers["Cache-Control"] == "no-store"


def test_bad_sessions_are_rejected(tmp_path):
    settings, client = make_client(tmp_path)
    with client:
        user = create_user(client, settings, "bad@example.com")
        bad = [
            session_json(confidence=1.5),
            session_json(word="   "),
            session_json(duration_ms=-1),
            session_json(signal=[0.0] * 2001),
            session_json(session_id="has spaces"),
            session_json(session_id="x" * 65),
        ]
        for payload in bad:
            assert client.post(f"{BASE}/sessions", headers=user, json=payload).status_code == 422, payload


def test_only_the_newest_100_sessions_are_kept(tmp_path):
    settings, client = make_client(tmp_path)
    with client:
        user = create_user(client, settings, "many@example.com")
        for index in range(102):
            started = f"2026-12-24T{index // 60:02d}:{index % 60:02d}:00Z"
            client.post(f"{BASE}/sessions", headers=user, json=session_json(str(index), started=started))
        ids = [item["id"] for item in client.get(f"{BASE}/sessions", headers=user).json()]
        assert len(ids) == 100 and "0" not in ids and "1" not in ids and ids[0] == "101"


def test_predict_waits_for_the_ai_model(tmp_path):
    settings, client = make_client(tmp_path)
    with client:
        user = create_user(client, settings, "ai@example.com")
        response = client.post(f"{BASE}/predict", headers=user, json={"channels": [[0.1] * 250] * 8})
        assert response.status_code == 503
        assert response.json()["detail"]["code"] == "model_not_connected"


class FakeModel:
    def __init__(self, result=None, error=None):
        self.result = result
        self.error = error
        self.seen = None

    def predict(self, channels, sample_rate_hz):
        self.seen = (len(channels), len(channels[0]), sample_rate_hz)
        if self.error:
            raise self.error
        return self.result


def test_predict_uses_the_connected_model(tmp_path):
    model = FakeModel(EegPrediction(word="WATER", confidence=0.91))
    settings, client = make_client(tmp_path, predictor=model)
    with client:
        user = create_user(client, settings, "model@example.com")
        response = client.post(
            f"{BASE}/predict", headers=user, json={"sample_rate_hz": 250, "channels": [[0.5] * 500] * 8}
        )
        assert response.status_code == 200
        assert response.json() == {"word": "WATER", "confidence": 0.91}
        assert model.seen == (8, 500, 250)

        for payload in (
            {"channels": []},
            {"channels": [[1.0] * 10, [1.0] * 9]},
            {"channels": [[]]},
            {"channels": [[0.0] * (250 * 61)]},
        ):
            assert client.post(f"{BASE}/predict", headers=user, json=payload).status_code == 422, payload


def test_predict_reports_model_problems(tmp_path):
    for model, code in (
        (FakeModel(error=EegPredictionError("Signal too noisy.")), 422),
        (FakeModel(error=RuntimeError("crash")), 500),
        (FakeModel({"word": "HELP", "confidence": 3}), 500),
    ):
        settings, client = make_client(tmp_path, predictor=model)
        with client:
            user = create_user(client, settings, f"p{code}{id(model)}@example.com")
            response = client.post(f"{BASE}/predict", headers=user, json={"channels": [[0.1] * 250]})
            assert response.status_code == code
            assert response.json()["detail"]["code"] == "prediction_failed"


def test_exact_json_the_app_sends_is_saved(tmp_path):
    """Dart's EegSession.toJson(): ISO time with milliseconds and Z, 400 rounded points."""
    settings, client = make_client(tmp_path)
    with client:
        user = create_user(client, settings, "app@example.com")
        payload = {
            "id": "1798066514301123",
            "started_at": "2026-12-23T22:55:14.301Z",
            "duration_ms": 8120,
            "word": "THANKS",
            "confidence": 0.8734216,
            "signal": [round((i % 37) / 10 - 1.8, 3) for i in range(400)],
            "is_demo": True,
        }
        response = client.post(f"{BASE}/sessions", headers=user, json=payload)
        assert response.status_code == 201, response.text
        back = client.get(f"{BASE}/sessions", headers=user).json()[0]
        assert back["id"] == payload["id"]
        assert back["started_at"] == "2026-12-23T22:55:14.301000Z"
        assert back["signal"] == payload["signal"]
        assert back["confidence"] == payload["confidence"]
