import '../bluetooth/headset_bluetooth.dart';
import '../home/speech_controller.dart';
import 'eeg_engine.dart';
import 'eeg_session_repository.dart';

/// Everything the EEG screens need, passed from Home as one object.
class EegServices {
  const EegServices({
    required this.gateway,
    required this.engine,
    required this.repository,
    required this.speech,
  });

  /// The existing BLE headset connection (read-only here).
  final HeadsetBluetoothGateway gateway;
  final EegEngine engine;
  final EegSessionRepository repository;

  /// Home's speech controller, so the result uses the user's voice settings.
  final SpeechController speech;
}
