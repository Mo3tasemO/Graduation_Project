import 'dart:math' as math;

import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences_platform_interface/in_memory_shared_preferences_async.dart';
import 'package:shared_preferences_platform_interface/shared_preferences_async_platform_interface.dart';

import 'package:mindspeak_flutter/eeg/eeg_engine.dart';
import 'package:mindspeak_flutter/eeg/eeg_models.dart';
import 'package:mindspeak_flutter/eeg/eeg_session_repository.dart';

EegSession _session(String id, DateTime startedAt, {double? confidence}) =>
    EegSession(
      id: id,
      startedAt: startedAt,
      duration: const Duration(seconds: 8),
      word: 'WATER',
      confidence: confidence,
      signal: const [0.1, -0.2, 0.3],
      isDemo: true,
    );

void main() {
  test('a session survives saving as JSON and loading again', () {
    final original = _session(
      '1',
      DateTime.utc(2026, 12, 3, 20, 30),
      confidence: 0.87,
    );
    final copy = EegSession.fromJson(original.toJson());

    expect(copy.id, '1');
    expect(copy.word, 'WATER');
    expect(copy.confidence, 0.87);
    expect(copy.duration, const Duration(seconds: 8));
    expect(copy.startedAt, original.startedAt);
    expect(copy.signal, [0.1, -0.2, 0.3]);
    expect(copy.isDemo, isTrue);
  });

  test('confidence is optional and low confidence is flagged', () {
    final none = _session('a', DateTime(2026));
    final low = _session('b', DateTime(2026), confidence: 0.4);
    final high = _session('c', DateTime(2026), confidence: 0.9);

    expect(EegSession.fromJson(none.toJson()).confidence, isNull);
    expect(none.isLowConfidence, isFalse);
    expect(low.isLowConfidence, isTrue);
    expect(high.isLowConfidence, isFalse);
  });

  test('helpers format duration and confidence', () {
    expect(formatEegDuration(const Duration(seconds: 75)), '01:15');
    expect(formatConfidence(0.873), '87%');
    expect(downsampleSignal(List<double>.filled(1000, 1), 400).length, 400);
    expect(downsampleSignal(const [1, 2, 3], 400), [1, 2, 3]);
  });

  test('saved sessions are kept per user, newest first, and can be deleted',
      () async {
    SharedPreferencesAsyncPlatform.instance =
        InMemorySharedPreferencesAsync.empty();
    final repository = LocalEegSessionRepository(userKey: 'user-1');
    final otherUser = LocalEegSessionRepository(userKey: 'user-2');

    await repository.saveSession(_session('old', DateTime(2026, 12, 1)));
    await repository.saveSession(_session('new', DateTime(2026, 12, 3)));

    var sessions = await repository.loadSessions();
    expect(sessions.map((item) => item.id), ['new', 'old']);
    expect(await otherUser.loadSessions(), isEmpty);

    await repository.deleteSession('old');
    sessions = await repository.loadSessions();
    expect(sessions.map((item) => item.id), ['new']);

    await repository.clear();
    expect(await repository.loadSessions(), isEmpty);
  });

  test('demo engine streams a signal and predicts a known word', () async {
    final engine = DemoEegEngine(
      random: math.Random(1),
      analysisDelay: Duration.zero,
    );
    expect(engine.isDemo, isTrue);

    final samples = <double>[];
    final subscription = engine.startRecording().listen(samples.addAll);
    await Future<void>.delayed(const Duration(milliseconds: 150));
    await subscription.cancel();
    await engine.stopRecording();
    expect(samples, isNotEmpty);

    final prediction = await engine.analyze(samples);
    expect(DemoEegEngine.words, contains(prediction.word));
    expect(prediction.confidence, inInclusiveRange(0.55, 0.97));
  });

  test('demo engine reports an empty recording as a readable error', () {
    final engine = DemoEegEngine(analysisDelay: Duration.zero);
    expect(engine.analyze(const []), throwsA(isA<EegException>()));
  });
}
