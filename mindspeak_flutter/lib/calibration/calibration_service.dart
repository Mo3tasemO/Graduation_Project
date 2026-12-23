import 'dart:async';
import 'dart:math' as math;

import '../auth_api.dart';
import '../bluetooth/headset_bluetooth.dart';

/// The word and repetition the user should imagine next.
class CalibrationPrompt {
  const CalibrationPrompt({required this.word, required this.repetition});

  final String word;
  final int repetition;

  static CalibrationPrompt? fromJson(Object? json) {
    if (json is! Map<String, dynamic>) return null;
    return CalibrationPrompt(
      word: json['word'] as String,
      repetition: json['repetition'] as int,
    );
  }
}

/// A calibration session as the backend reports it after every change.
class CalibrationProgress {
  const CalibrationProgress({
    required this.sessionId,
    required this.status,
    required this.words,
    required this.recordedSamples,
    required this.totalSamples,
    required this.sampleRateHz,
    required this.channelCount,
    this.nextPrompt,
  });

  final int sessionId;
  final String status;
  final List<String> words;
  final int recordedSamples;
  final int totalSamples;
  final int sampleRateHz;
  final int channelCount;
  final CalibrationPrompt? nextPrompt;

  bool get allRecorded => nextPrompt == null;
  bool get isCompleted => status == 'completed';

  factory CalibrationProgress.fromJson(Map<String, dynamic> json) =>
      CalibrationProgress(
        sessionId: json['id'] as int,
        status: json['status'] as String,
        words: (json['words'] as List<dynamic>).cast<String>(),
        recordedSamples: json['recorded_samples'] as int,
        totalSamples: json['total_samples'] as int,
        sampleRateHz: json['sample_rate_hz'] as int,
        channelCount: json['channel_count'] as int,
        nextPrompt: CalibrationPrompt.fromJson(json['next_prompt']),
      );
}

/// Talks to the backend calibration API.
abstract interface class CalibrationRepository {
  Future<CalibrationProgress> start({
    String? deviceName,
    String signalSource = 'headset',
  });
  Future<CalibrationProgress> recordSample(
    int sessionId,
    String word,
    List<List<int>> channels, {
    int droppedFrames = 0,
  });
  Future<CalibrationProgress> complete(int sessionId);
  Future<bool> isCalibrated();
}

class ApiCalibrationRepository implements CalibrationRepository {
  const ApiCalibrationRepository();

  @override
  Future<CalibrationProgress> start({
    String? deviceName,
    String signalSource = 'headset',
  }) async => CalibrationProgress.fromJson(
    await AuthApi.startCalibration(
      deviceName: deviceName,
      signalSource: signalSource,
    ),
  );

  @override
  Future<CalibrationProgress> recordSample(
    int sessionId,
    String word,
    List<List<int>> channels, {
    int droppedFrames = 0,
  }) async => CalibrationProgress.fromJson(
    await AuthApi.addCalibrationSample(
      sessionId,
      word,
      channels,
      droppedFrames: droppedFrames,
    ),
  );

  @override
  Future<CalibrationProgress> complete(int sessionId) async =>
      CalibrationProgress.fromJson(
        await AuthApi.completeCalibration(sessionId),
      );

  @override
  Future<bool> isCalibrated() async =>
      (await AuthApi.getCalibrationStatus())['calibrated'] == true;
}

/// One recorded calibration sample: one list of raw 24-bit counts per channel.
class EegRecording {
  const EegRecording(this.channels, {this.droppedFrames = 0});

  final List<List<int>> channels;

  /// Frames the headset sent but the phone did not receive (counter gaps).
  final int droppedFrames;
}

/// Why a recording from the headset could not be made.
class EegRecordingException implements Exception {
  const EegRecordingException(this.reason);

  /// "no_data": connected, but no EEG frames arrived.
  /// "disconnected": the headset disconnected while recording.
  final String reason;

  @override
  String toString() => 'EegRecordingException($reason)';
}

/// Where calibration EEG comes from.
abstract interface class EegSource {
  /// True when the data is made up rather than read from the headset.
  bool get isSimulated;

  /// Records [duration] of EEG.
  Future<EegRecording> record(
    Duration duration, {
    required int channelCount,
    required int sampleRateHz,
  });
}

/// Turns the headset's byte stream into frames.
///
/// Frame (27 bytes, the same as the firmware and the PC viewer):
/// `A0 | counter | 8 channels x 3 bytes (24-bit signed, big-endian) | C0`.
/// Bytes can arrive split across notifications or several frames at once.
class EegFrameDecoder {
  EegFrameDecoder({this.channelCount = 8});

  static const header = 0xA0;
  static const footer = 0xC0;

  final int channelCount;
  final List<int> _buffer = [];
  int? _lastCounter;

  /// Frames lost in transit, counted from gaps in the 8-bit frame counter.
  int droppedFrames = 0;

  int get frameLength => 3 + channelCount * 3;

  /// Adds received bytes and returns every complete frame (one value per channel).
  List<List<int>> add(List<int> bytes) {
    _buffer.addAll(bytes);
    final frames = <List<int>>[];
    while (true) {
      final start = _buffer.indexOf(header);
      if (start < 0) {
        _buffer.clear();
        break;
      }
      if (start > 0) _buffer.removeRange(0, start);
      if (_buffer.length < frameLength) break;
      if (_buffer[frameLength - 1] != footer) {
        // Not a real frame start: skip this header byte and look again.
        _buffer.removeAt(0);
        continue;
      }
      final counter = _buffer[1];
      final last = _lastCounter;
      if (last != null) {
        final gap = (counter - last - 1) & 0xFF;
        if (gap < 128) droppedFrames += gap;
      }
      _lastCounter = counter;
      final values = List<int>.generate(channelCount, (channel) {
        final i = 2 + channel * 3;
        final raw = (_buffer[i] << 16) | (_buffer[i + 1] << 8) | _buffer[i + 2];
        return raw & 0x800000 != 0 ? raw - 0x1000000 : raw;
      });
      frames.add(values);
      _buffer.removeRange(0, frameLength);
    }
    return frames;
  }
}

/// Records real EEG from the connected MindSpeak headset.
class HeadsetEegSource implements EegSource {
  HeadsetEegSource(
    this.headset, {
    this.connection,
    this.firstDataTimeout = const Duration(seconds: 3),
  });

  final HeadsetEegStream headset;

  /// Connection updates, so a disconnect during recording stops it at once.
  final Stream<HeadsetSnapshot>? connection;

  /// How long to wait for the first frame before reporting "no data".
  final Duration firstDataTimeout;

  @override
  bool get isSimulated => false;

  @override
  Future<EegRecording> record(
    Duration duration, {
    required int channelCount,
    required int sampleRateHz,
  }) async {
    final needed = (duration.inMilliseconds * sampleRateHz) ~/ 1000;
    final decoder = EegFrameDecoder(channelCount: channelCount);
    final frames = <List<int>>[];
    final done = Completer<EegRecording>();
    StreamSubscription<List<int>>? data;
    StreamSubscription<HeadsetSnapshot>? link;
    Timer? noData;
    Timer? overall;

    void finish({EegRecording? result, Object? error}) {
      if (done.isCompleted) return;
      noData?.cancel();
      overall?.cancel();
      unawaited(data?.cancel());
      unawaited(link?.cancel());
      if (error != null) {
        done.completeError(error);
      } else {
        done.complete(result);
      }
    }

    data = headset.eegBytes.listen((bytes) {
      final decoded = decoder.add(bytes);
      if (decoded.isEmpty) return;
      noData?.cancel();
      frames.addAll(decoded);
      if (frames.length >= needed) {
        final used = frames.sublist(0, needed);
        finish(
          result: EegRecording(
            List<List<int>>.generate(
              channelCount,
              (channel) => [for (final frame in used) frame[channel]],
            ),
            droppedFrames: decoder.droppedFrames,
          ),
        );
      }
    });
    link = connection?.listen((snapshot) {
      if (!snapshot.isConnected) {
        finish(error: const EegRecordingException('disconnected'));
      }
    });
    noData = Timer(firstDataTimeout, () {
      if (frames.isEmpty) finish(error: const EegRecordingException('no_data'));
    });
    // Data stopped part-way: give up after twice the recording time.
    overall = Timer(duration * 2 + firstDataTimeout, () {
      finish(error: const EegRecordingException('no_data'));
    });
    return done.future;
  }
}

/// Made-up EEG-like signal, used by tests. The app itself records from the
/// headset ([HeadsetEegSource]).
class SimulatedEegSource implements EegSource {
  SimulatedEegSource({math.Random? random, this.waitForRecording = true})
    : _random = random ?? math.Random();

  final math.Random _random;

  /// Tests turn this off so they do not wait for the recording time.
  final bool waitForRecording;

  // ADS1299 with gain 24 and 4.5 V reference: about 0.0224 microvolts per count.
  static const double _countsPerMicrovolt = 1 / 0.0224;

  @override
  bool get isSimulated => true;

  @override
  Future<EegRecording> record(
    Duration duration, {
    required int channelCount,
    required int sampleRateHz,
  }) async {
    if (waitForRecording) await Future<void>.delayed(duration);
    final frames = (duration.inMilliseconds * sampleRateHz) ~/ 1000;
    return EegRecording(List<List<int>>.generate(channelCount, (channel) {
      final phase = _random.nextDouble() * 2 * math.pi;
      final alpha = 8 + _random.nextDouble() * 12; // 8-20 microvolts
      return List<int>.generate(frames, (i) {
        final t = i / sampleRateHz;
        final microvolts =
            alpha * math.sin(2 * math.pi * 10 * t + phase) +
            4 * math.sin(2 * math.pi * 22 * t + channel) +
            (_random.nextDouble() - 0.5) * 6;
        return (microvolts * _countsPerMicrovolt).round();
      });
    }));
  }
}
