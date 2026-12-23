# MindSpeak Backend

This independent FastAPI service provides email-verified account registration, login, bearer-token sessions, and email-based password recovery. It uses its own SQLite database under this folder. It does not use the unrelated Node.js service in `Codes/app/server/`.

The protected `GET /api/v1/me` and `PUT /api/v1/me` routes provide each signed-in user their own profile. The additive profile migration adds optional age, medical notes, and a validated small image data URI to the existing users table without changing the primary key or deleting existing rows. Profile updates cannot change the account ID or email. Medical notes are accessible only through the authenticated user's own token; protect the local database file as sensitive data.

## Main parts

- `app/main.py` creates the FastAPI app, database tables, health endpoint, and local Flutter web CORS policy. Startup applies additive database changes and marks pre-verification legacy users as verified, preserving their existing accounts.
- `app/routes.py` contains registration, login, protected profile, and password recovery endpoints.
- `app/home_routes.py` contains JWT-protected per-user phrases, speech history, and speech preferences.
- `app/home_schemas.py` validates Home data and response limits.
- `app/schemas.py` validates incoming requests and limits response fields.
- `app/models.py` defines users, verification/reset state, and the additive custom phrase, message history, and speech preference tables.
- `app/security.py` hashes passwords with Argon2, signs JWT access tokens, and creates keyed hashes for reset secrets.
- `app/mailer.py` sends verification and reset codes through SMTP with plain-text and HTML email templates; codes are never logged or returned by API endpoints.
- `app/config.py` reads private settings from environment variables or `.env`.
- `app/database.py` creates a separate SQLite connection and sessions.

## Windows setup (PowerShell)

Open PowerShell in `mindspeak_backend`:

```powershell
py -m venv .venv
.\.venv\Scripts\Activate.ps1
python -m pip install --upgrade pip
pip install -r requirements.txt
Copy-Item .env.example .env
```

Generate a private JWT signing key:

```powershell
python -c "import secrets; print(secrets.token_urlsafe(48))"
```

Put the generated value in `JWT_SECRET_KEY` in `.env`. The API rejects the example placeholder until it is replaced. Do not commit or share `.env`.

## Enable registration and password-recovery email

Registration verification and password recovery require a complete SMTP configuration. Copy `.env.example` to `.env` and set:

- `SMTP_HOST`: for Gmail, `smtp.gmail.com`.
- `SMTP_PORT`: `587` for STARTTLS.
- `SMTP_USERNAME`: your test Gmail address.
- `SMTP_PASSWORD`: a Google App Password, not your regular Gmail password.
- `SMTP_FROM_EMAIL`: the same Gmail address, or a sender alias permitted by Google.
- `SMTP_USE_STARTTLS`: `true`; authenticated SMTP and verification messages require encrypted transport.

For Gmail, enable 2-Step Verification on a dedicated test account, then create an App Password in that Google Account's security settings. Remove spaces when copying the generated app password into `.env`. The `.env` file is git-ignored. The backend can start with all SMTP values unset, but registration and reset return `503 email_not_configured`. A partial configuration fails settings validation at startup. SMTP errors return `503 email_delivery_failed`; registration does not save a pending record or claim success if delivery fails.

## Run the API

```powershell
.\.venv\Scripts\python.exe -m uvicorn app.main:app --host 127.0.0.1 --port 8001
```

Open `http://127.0.0.1:8001/docs` for interactive Swagger documentation. The first run creates `mindspeak.db` and its tables in this folder. A relative SQLite `DATABASE_URL` (such as the default `sqlite:///./mindspeak.db`) is always resolved inside `mindspeak_backend`, whichever folder the server is started from, so a second empty database is not created by accident. If `.env` is missing or `JWT_SECRET_KEY` is not set, startup stops with a short message explaining the fix. The backend only permits browser requests from localhost during development.

## Authentication rules

- Registration requires a first name and a last name (Arabic or English; an older app build may send one `name` field with at least two words). Profile edits accept any non-empty display name. Registration sends a verification code and creates a pending row only; there is no user account and login is rejected until the code is verified.
- Registration pending data contains an Argon2 password hash and keyed verification-code hash, never plaintext secrets. The code expires after five minutes, allows five attempts, and can be requested after a 60-second cooldown (maximum three requests per hour). A pending registration expires after 24 hours; expired rows are removed during registration, resend, or verification requests.
- Successful email verification atomically creates the user, records the verified timestamp, removes the pending registration, and returns a JWT.
- Email addresses are validated, normalized to lowercase, and unique.
- Passwords need 8–128 characters, an uppercase and lowercase letter, a number, and a symbol.
- Passwords are stored using Argon2 hashes.
- Login returns a 30-minute JWT bearer token. User responses never include password hashes.
- The Flutter client stores the token in `flutter_secure_storage` and validates it with `GET /api/v1/me` when the app opens, so users stay signed in across restarts. Login and email verification also return a `refresh_token` (valid `REFRESH_TOKEN_EXPIRE_DAYS`, default 30). When the 30-minute access token expires, the app calls `POST /api/v1/auth/refresh` automatically and retries, so the password is asked for again only after 30 days without use, after logout, or after a password reset. Refresh tokens are random, stored only as keyed hashes in `refresh_tokens`, and rotated on every use; reusing an old one revokes that sign-in everywhere. If biometric unlock is enabled in Settings, the device check runs before the saved session is restored.
- Reset codes expire after five minutes, can be requested once per 60 seconds (maximum three requests per hour), and allow five verification attempts.
- A verified reset token expires after ten minutes and can only be used once. Reset codes and reset tokens are stored as keyed hashes, not plaintext.

## Endpoints

All auth paths below are prefixed by `/api/v1`.

| Method | Path | Purpose |
|---|---|---|
| `GET` | `/health` | Check the API and SQLite database. |
| `POST` | `/api/v1/auth/register` | Begin registration and send a code. Requires `name`, `email`, `password`. Returns `202`; does not create a user. |
| `POST` | `/api/v1/auth/verify-email` | Verify `email` and six-digit `code`; creates the user and returns a bearer token. |
| `POST` | `/api/v1/auth/resend-verification-code` | Resend a code for the pending `email`, subject to cooldown and request limits. |
| `POST` | `/api/v1/auth/login` | Authenticate and return an access token and a refresh token. Requires `email`, `password`. |
| `POST` | `/api/v1/auth/refresh` | Trade `refresh_token` for a new access token and a new refresh token (the old one stops working). `401` means log in again. |
| `POST` | `/api/v1/auth/logout` | Revoke this device's `refresh_token`. Always returns `200`. |
| `GET` | `/api/v1/me` | Get the current user's profile. Send `Authorization: Bearer <access_token>`. |
| `POST` | `/api/v1/auth/forgot-password` | Request a reset email. Requires `email`; response never contains a code. |
| `POST` | `/api/v1/auth/verify-reset-code` | Verify `email` and six-digit `code`; returns a short-lived `reset_token`. |
| `POST` | `/api/v1/auth/reset-password` | Requires `email`, `reset_token`, and strong `new_password`. Signs out every device (revokes all refresh tokens). |
| `GET` | `/api/v1/home/phrases` | List the signed-in user's custom phrases. |
| `POST` | `/api/v1/home/phrases` | Save a 1–100 character custom phrase. |
| `PUT` | `/api/v1/home/phrases/{phrase_id}` | Edit one of the signed-in user's phrases. |
| `DELETE` | `/api/v1/home/phrases/{phrase_id}` | Delete one of the signed-in user's phrases. |
| `GET` | `/api/v1/home/history?limit=50` | Get up to 100 of the signed-in user's most recent messages. |
| `POST` | `/api/v1/home/history` | Record text accepted by the local TTS engine (maximum 500 characters). |
| `DELETE` | `/api/v1/home/history/{entry_id}` | Delete one of the signed-in user's history entries. |
| `DELETE` | `/api/v1/home/history` | Clear only the signed-in user's history. |
| `GET` | `/api/v1/home/preferences` | Get speech language/voice/rate/volume selections. |
| `PUT` | `/api/v1/home/preferences` | Save the signed-in user's speech settings. |
| `GET` | `/api/v1/calibration/status` | Whether the signed-in user has completed calibration, and any unfinished session. |
| `POST` | `/api/v1/calibration/sessions` | Start a calibration session (cancels an unfinished one). |
| `GET` | `/api/v1/calibration/sessions` | List the user's calibration sessions with progress. |
| `GET` | `/api/v1/calibration/sessions/{session_id}` | One session's progress and the next word to record. |
| `POST` | `/api/v1/calibration/sessions/{session_id}/samples` | Save one EEG sample for a word (re-sending a repetition replaces it). |
| `GET` | `/api/v1/calibration/sessions/{session_id}/samples/{sample_id}` | Get a sample's raw channel data back. |
| `POST` | `/api/v1/calibration/sessions/{session_id}/complete` | Finish the session once every sample is recorded. |
| `POST` | `/api/v1/calibration/sessions/{session_id}/cancel` | Stop an unfinished session. |
| `DELETE` | `/api/v1/calibration/sessions/{session_id}` | Delete a session and its samples. |
| `GET` | `/api/v1/eeg/sessions` | The user's saved "speak with your mind" sessions, newest first (up to 100). |
| `POST` | `/api/v1/eeg/sessions` | Save a session; saving the same `id` again updates it. |
| `GET` | `/api/v1/eeg/sessions/{id}` | One saved session. |
| `DELETE` | `/api/v1/eeg/sessions/{id}` | Delete one session. |
| `DELETE` | `/api/v1/eeg/sessions` | Delete all of the user's sessions. |
| `POST` | `/api/v1/eeg/predict` | Ask the AI model which word a recording means (503 until the model is connected). |

Registration request example (this begins verification; it does not immediately create a user):

```json
{"name":"Sara Ahmed Ali Hassan","email":"sara@example.com","password":"StrongPass1!"}
```

## Calibration

During calibration the user imagines each word while the app records EEG from the headset.
Defaults match the headset firmware (ADS1299): 8 channels, 250 readings per second per channel,
words `HELP`, `WATER`, `YES`, `NO`, `THANKS`, one sample per word. A session can set its own
`words` (up to 20), `samples_per_word` (up to 10), `channel_count` and `sample_rate_hz`.

Start a session (all fields are optional):

```json
{"device_name":"MindSpeak_Device","samples_per_word":1,"signal_source":"headset"}
```

`signal_source` is `headset` (default) for real EEG, or `simulated` for test data.
Only a completed `headset` session makes `GET /calibration/status` report `calibrated: true`.
The app only records while the headset is connected and sends `dropped_frames`
(frames lost between headset and phone) with each sample.

Each sample sends one list per channel of raw 24-bit signed counts (-8388608 to 8388607),
0.5 to 10 seconds long (125 to 2500 readings at 250 Hz). Leave out `repetition` to record
the next missing one. Shortened example:

```json
{"word":"HELP","channels":[[12, -40, 33], [8, 15, -2], [0, 1, 2], [3, 4, 5], [6, 7, 8], [9, 10, 11], [12, 13, 14], [15, 16, 17]]}
```

Every session response includes `recorded_samples`, `total_samples` and `next_prompt`
(the word and repetition to show next, or `null` when all are recorded). Samples are stored
compactly as binary in the `calibration_samples` table and returned unchanged.

## EEG sessions and the AI model

The app's EEG screens (record, AI result, history) save each session with
`POST /api/v1/eeg/sessions`, using the same JSON as the app's `EegSession.toJson()`:

```json
{"id":"1798065000000000","started_at":"2026-12-24T00:40:00Z","duration_ms":8250,
 "word":"HELP","confidence":0.87,"signal":[0.125,-0.5,0.75],"is_demo":true}
```

`id` is chosen by the app; each user has their own ids. `signal` is the short copy used for the
graph (at most 2000 numbers). `is_demo` marks results from the demo engine.

`POST /api/v1/eeg/predict` takes `{"sample_rate_hz":250,"channels":[[...],[...]]}` and returns
`{"word":"WATER","confidence":0.91}`. Until the AI model is connected it answers
`503 {"detail":{"code":"model_not_connected"}}`, so the app never shows a made-up word as real.
To connect the model, see `app/eeg_ai.py`.

## Run backend tests

```powershell
python -m pytest -q
```

Tests use temporary SQLite files and a fake mail sender. They verify that a user cannot log in before email verification, pending passwords/codes are hashed, verification creates the user, duplicate emails and invalid data are rejected, resend and attempt limits work, reset is one-time, password replacement works, legacy user data survives the additive schema migration, and Home endpoints enforce per-user isolation. They do not send a real email or modify the configured database.

## Flutter connection

From `mindspeak_flutter`, resolve dependencies, then run the app:

```powershell
flutter pub get
flutter run -d chrome --dart-define=MINDSPEAK_API_URL=http://127.0.0.1:8001/api/v1
```

For an Android emulator, use `http://10.0.2.2:8001/api/v1` as the define value. For a physical device, use the development computer's LAN IP and ensure the backend is bound to an interface reachable on that network. Use HTTPS for non-local deployments. Start the API separately from the Flutter app.

## Admin dashboard

The separate `mindspeak_admin` site is served by FastAPI at `http://127.0.0.1:8001/admin/` and queries the same configured SQLite database. It does not use mock data. Start FastAPI on port 8001, then open that URL in Chrome, or double-click `Open_MindSpeak_Dashboard.bat` in the repository root, which uses the backend's `.venv`, starts FastAPI on port 8001 if it is not already running, waits for `/health`, and opens the dashboard.

Provision the first administrator locally from this backend directory:

```powershell
.\.venv\Scripts\python.exe -m app.admin_cli create-first-admin
```

The command confirms that the configured database file and existing `users` table are present, creates only the additive `admin_accounts` table, and prompts for an email and a hidden password. The password must be 12–128 characters with uppercase, lowercase, a number, and a symbol; it is stored as an Argon2 hash. The command refuses to create a second administrator. There is no public admin signup and no default admin credential. Do not point `DATABASE_URL` at a new empty database when provisioning.

Admin JWTs use a separately derived signing key and an admin-only audience/type, so normal user tokens are rejected. User listing and statistics require admin authorization on every request. Only the sign-in endpoint is unauthenticated; it is rate-limited to five failures per client IP in 15 minutes. For public deployment, use HTTPS and a shared persistent rate limiter.

See [`../mindspeak_admin/README.md`](../mindspeak_admin/README.md) for complete Windows setup and run instructions.
