# EEG session screens and AI integration

The EEG flow lives in `lib/eeg/` and is reached from the **Speak with your mind** card at the bottom of Home.

```
Home → EEG Session (record) → Processing → AI Result → Save → Session History → Session Details
```

| File | Screen / role |
|---|---|
| `eeg_session_screen.dart` | Recording: status, timer, live EEG waveform, real BLE headset status, Finish (enabled after 3 s, auto-stops at 30 s) |
| `eeg_processing_screen.dart` | Analysing animation, 30 s timeout, clear error state with retry / record again |
| `eeg_result_screen.dart` | Predicted word, confidence (with low-confidence warning below 60 %), Speak word (uses Home's voice settings), Save, Try again |
| `eeg_history_screen.dart` | Saved sessions list and Session Details (date, duration, word, confidence, EEG graph, delete) |
| `eeg_engine.dart` | **The only place the AI/headset is connected** (`EegEngine` interface + `DemoEegEngine`) |
| `eeg_session_repository.dart` | The saving interface and the on-device store (one list per user) |
| `eeg_api_repository.dart` | Saves sessions on the MindSpeak server (used by default) |
| `eeg_models.dart`, `eeg_ui.dart`, `eeg_services.dart` | Shared data types and widgets |

## Demo mode (current state)

Until the headset's EEG data and the AI model are ready, `DemoEegEngine` simulates a 250 Hz signal and returns one of the calibration words with a random confidence. Every screen shows a **Demo mode** notice, and saved sessions are marked *Demo*, so simulated results are never presented as real.

## Connecting the real AI

1. Create a class that implements `EegEngine`:
   - `startRecording()` – emit batches of samples (from the headset's BLE notifications once the GATT UUIDs and packet format are known; see `BLE_HARDWARE_NOTES.md`).
   - `analyze(signal)` – send the signal to the AI (for example a new FastAPI endpoint) and return `EegPrediction(word: ..., confidence: ...)`. Throw `EegException('readable message')` on failure.
   - `isDemo` → `false`, `requiresHeadset` → `true`.
2. Pass it in `main.dart`: `HomeScreen(..., eegEngine: RealEegEngine())`.

No screen needs to change. Things to agree with the AI teammate: sample rate, channels, units, the request/response format and the list of words the model can predict.

## Saving sessions on the backend

Sessions are saved on the server (`/api/v1/eeg/sessions`, see `mindspeak_backend/README.md`)
by `ApiEegSessionRepository` in `eeg_api_repository.dart`, which Home uses by default.
Sessions that were saved on the phone before are uploaded the first time History opens.

## The AI model on the backend

`POST /api/v1/eeg/predict` takes `{"sample_rate_hz":250,"channels":[[...]]}` and returns
`{"word":..., "confidence":...}`; `AuthApi.predictEeg` calls it. Until the AI model is
connected in `mindspeak_backend/app/eeg_ai.py` it answers 503, so keep `DemoEegEngine`
until then.

## Tests

`test/eeg_session_test.dart` covers the session data format, per-user storage and the demo engine.
