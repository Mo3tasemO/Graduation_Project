import 'dart:async';
import 'dart:math' as math;

import 'eeg_models.dart';

/// The single connection point between the screens and the EEG/AI side.
///
/// The screens only talk to this interface. Today the app uses
/// [DemoEegEngine]. When the headset protocol and the AI model are ready,
/// add a new class that implements this interface (for example one that reads
/// the headset's BLE notifications and sends the signal to the backend) and
/// pass it to `HomeScreen(eegEngine: ...)`. No screen has to change.
abstract interface class EegEngine {
  /// True while the signal and the prediction are simulated.
  bool get isDemo;

  /// When true, a session can only start while the BLE headset is connected.
  bool get requiresHeadset;

  /// Starts recording. Emits batches of signal samples (microvolts or any
  /// consistent unit) until [stopRecording] is called.
  Stream<List<double>> startRecording();

  Future<void> stopRecording();

  /// Sends the recorded signal to the AI and returns the predicted word.
  /// Throw [EegException] with a readable message when it fails.
  Future<EegPrediction> analyze(List<double> signal);
}

/// Simulated EEG for building and demonstrating the UI before the real
/// headset data and AI model are available. Everything it produces is shown
/// to the user as "Demo".
class DemoEegEngine implements EegEngine {
  DemoEegEngine({
    math.Random? random,
    this.analysisDelay = const Duration(milliseconds: 2600),
  }) : _random = random ?? math.Random();

  /// Same words as the calibration screen.
  static const words = ['HELP', 'WATER', 'YES', 'NO', 'THANKS'];
  static const sampleRate = 250;
  static const _batchInterval = Duration(milliseconds: 40);
  static const _samplesPerBatch = 10; // 10 samples / 40 ms = 250 Hz

  final math.Random _random;
  final Duration analysisDelay;
  Timer? _timer;
  StreamController<List<double>>? _controller;
  double _time = 0;

  @override
  bool get isDemo => true;

  @override
  bool get requiresHeadset => false;

  @override
  Stream<List<double>> startRecording() {
    _timer?.cancel();
    _controller?.close();
    final controller = StreamController<List<double>>();
    _controller = controller;
    _time = 0;
    _timer = Timer.periodic(_batchInterval, (_) {
      if (controller.isClosed) return;
      controller.add(
        List<double>.generate(_samplesPerBatch, (_) => _nextSample()),
      );
    });
    return controller.stream;
  }

  /// Alpha (10 Hz) and beta (21 Hz) rhythms, a slow drift and some noise:
  /// close enough to look like a real EEG trace.
  double _nextSample() {
    _time += 1 / sampleRate;
    final alpha = math.sin(2 * math.pi * 10 * _time) * 0.6;
    final beta = math.sin(2 * math.pi * 21 * _time + 1) * 0.25;
    final drift = math.sin(2 * math.pi * 1.2 * _time) * 0.3;
    final noise = (_random.nextDouble() - 0.5) * 0.35;
    return alpha + beta + drift + noise;
  }

  @override
  Future<void> stopRecording() async {
    _timer?.cancel();
    _timer = null;
    // Not awaited: a closed stream without a listener never completes.
    _controller?.close();
    _controller = null;
  }

  @override
  Future<EegPrediction> analyze(List<double> signal) async {
    await Future<void>.delayed(analysisDelay);
    if (signal.isEmpty) {
      throw const EegException('No signal was recorded. Please try again.');
    }
    return EegPrediction(
      word: words[_random.nextInt(words.length)],
      confidence: 0.55 + _random.nextDouble() * 0.42,
    );
  }
}
