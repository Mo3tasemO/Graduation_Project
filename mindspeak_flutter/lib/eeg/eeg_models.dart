/// Data types shared by the EEG session screens.
///
/// These describe what the app keeps about one brain-signal session. They do
/// not depend on where the prediction comes from (demo engine now, the real
/// AI model later), so the screens never need to change when the AI is wired.
library;

/// Below this confidence the result screen suggests recording again.
const lowConfidenceThreshold = 0.6;

/// How many signal points are kept with a saved session (enough for a graph,
/// small enough to store on the phone).
const storedSignalPoints = 400;

/// What the AI returns for one recording.
class EegPrediction {
  const EegPrediction({required this.word, this.confidence});

  final String word;

  /// 0.0 – 1.0. `null` when the AI does not provide a confidence score.
  final double? confidence;
}

/// A finished session: when it happened, how long it lasted and its result.
class EegSession {
  const EegSession({
    required this.id,
    required this.startedAt,
    required this.duration,
    required this.word,
    this.confidence,
    this.signal = const [],
    this.isDemo = false,
  });

  final String id;
  final DateTime startedAt;
  final Duration duration;
  final String word;
  final double? confidence;

  /// A down-sampled copy of the recorded signal, used for the graph.
  final List<double> signal;

  /// True when the signal and the word were simulated by the demo engine.
  final bool isDemo;

  bool get isLowConfidence =>
      confidence != null && confidence! < lowConfidenceThreshold;

  Map<String, dynamic> toJson() => {
    'id': id,
    'started_at': startedAt.toUtc().toIso8601String(),
    'duration_ms': duration.inMilliseconds,
    'word': word,
    'confidence': confidence,
    'signal': [for (final value in signal) _round(value)],
    'is_demo': isDemo,
  };

  factory EegSession.fromJson(Map<String, dynamic> json) => EegSession(
    id: json['id'] as String,
    startedAt: DateTime.parse(json['started_at'] as String),
    duration: Duration(milliseconds: (json['duration_ms'] as num).toInt()),
    word: json['word'] as String,
    confidence: (json['confidence'] as num?)?.toDouble(),
    signal: [
      for (final value in (json['signal'] as List? ?? const []))
        (value as num).toDouble(),
    ],
    isDemo: json['is_demo'] == true,
  );

  static double _round(double value) =>
      double.parse(value.toStringAsFixed(3));
}

/// Problems the user should read (shown as-is on screen).
class EegException implements Exception {
  const EegException(this.message);
  final String message;

  @override
  String toString() => message;
}

/// Keeps at most [maxPoints] evenly spaced values.
List<double> downsampleSignal(List<double> values, int maxPoints) {
  if (values.length <= maxPoints) return List<double>.of(values);
  final step = values.length / maxPoints;
  return List<double>.generate(
    maxPoints,
    (index) => values[(index * step).floor()],
  );
}

/// 75 seconds → "01:15".
String formatEegDuration(Duration value) {
  String two(int number) => number.toString().padLeft(2, '0');
  return '${two(value.inMinutes)}:${two(value.inSeconds.remainder(60))}';
}

/// Same date style as the message history: "2026-12-03 · 21:30".
String formatEegDate(DateTime value) {
  final local = value.toLocal();
  String two(int number) => number.toString().padLeft(2, '0');
  return '${local.year}-${two(local.month)}-${two(local.day)} · '
      '${two(local.hour)}:${two(local.minute)}';
}

/// 0.873 → "87%".
String formatConfidence(double value) => '${(value * 100).round()}%';
