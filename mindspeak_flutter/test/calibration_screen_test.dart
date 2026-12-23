import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:mindspeak_flutter/auth_api.dart';
import 'package:mindspeak_flutter/bluetooth/headset_bluetooth.dart';
import 'package:mindspeak_flutter/calibration/calibration_service.dart';
import 'package:mindspeak_flutter/main.dart';

const _words = ['HELP', 'WATER', 'YES', 'NO', 'THANKS'];
const _connected = HeadsetSnapshot(
  status: HeadsetConnectionStatus.connected,
  devices: [HeadsetDevice(id: 'hs-1', name: 'MindSpeak_Device')],
  selectedDeviceId: 'hs-1',
);

void main() {
  setUp(() {
    final view =
        TestWidgetsFlutterBinding.instance.platformDispatcher.views.first;
    view.physicalSize = const Size(1080, 2340);
    view.devicePixelRatio = 3;
  });
  tearDown(() {
    final view =
        TestWidgetsFlutterBinding.instance.platformDispatcher.views.first;
    view.resetPhysicalSize();
    view.resetDevicePixelRatio();
  });

  testWidgets('with the headset connected every word is recorded and saved', (
    tester,
  ) async {
    final repository = _FakeCalibrationRepository();
    final gateway = _FakeHeadsetGateway(_connected);
    await tester.pumpWidget(_screen(repository, gateway));
    await tester.pumpAndSettle();

    expect(find.text('Headset connected · MindSpeak_Device'), findsOneWidget);
    expect(repository.startedWith, 'MindSpeak_Device');
    expect(find.text('1 of 5'), findsOneWidget);

    for (final word in _words) {
      expect(find.text(word), findsOneWidget);
      await tester.tap(find.text('Record sample'));
      await tester.pumpAndSettle();
    }

    expect(find.text('All set!'), findsOneWidget);
    expect(repository.samples.map((sample) => sample.word), _words);
    for (final sample in repository.samples) {
      expect(sample.channels, hasLength(8));
      expect(sample.channels.first, hasLength(750)); // 3 s at 250 Hz
    }
    expect(repository.completed, isTrue);
  });

  testWidgets('without the headset nothing starts until it connects', (
    tester,
  ) async {
    final repository = _FakeCalibrationRepository();
    final gateway = _FakeHeadsetGateway(const HeadsetSnapshot());
    await tester.pumpWidget(_screen(repository, gateway));
    await tester.pumpAndSettle();

    expect(find.text('Connect your headset'), findsOneWidget);
    expect(find.text('Connect headset'), findsOneWidget);
    expect(find.text('Record sample'), findsNothing);
    expect(repository.startedWith, isNull, reason: 'no session without headset');

    gateway.emit(_connected);
    await tester.pumpAndSettle();
    expect(repository.startedWith, 'MindSpeak_Device');
    expect(find.text('HELP'), findsOneWidget);
    expect(find.text('Record sample'), findsOneWidget);

    // Losing the headset stops calibration again, keeping the progress.
    gateway.emit(
      const HeadsetSnapshot(status: HeadsetConnectionStatus.connectionLost),
    );
    await tester.pumpAndSettle();
    expect(find.text('Connect your headset'), findsOneWidget);
    gateway.emit(_connected);
    await tester.pumpAndSettle();
    expect(find.text('HELP'), findsOneWidget);
    expect(repository.startCount, 1);
  });

  testWidgets('a server error shows the message and Try again recovers', (
    tester,
  ) async {
    final repository = _FakeCalibrationRepository(failStartOnce: true);
    await tester.pumpWidget(
      _screen(repository, _FakeHeadsetGateway(_connected)),
    );
    await tester.pumpAndSettle();

    expect(find.text('Server is down'), findsOneWidget);
    await tester.tap(find.text('Try again'));
    await tester.pumpAndSettle();
    expect(find.text('HELP'), findsOneWidget);
  });

  group('EegFrameDecoder', () {
    List<int> frame(int counter, List<int> values) => [
      0xA0,
      counter,
      for (final v in values) ...[(v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF],
      0xC0,
    ];

    test('decodes signed 24-bit channels across split notifications', () {
      final decoder = EegFrameDecoder();
      final bytes = [
        0x11, // noise before the first header
        ...frame(1, [0, 1, -1, 8388607, -8388608, 256, -256, 42]),
        ...frame(2, [5, 5, 5, 5, 5, 5, 5, 5]),
      ];
      final first = decoder.add(bytes.sublist(0, 20));
      final rest = decoder.add(bytes.sublist(20));
      expect(first, isEmpty);
      expect(rest, [
        [0, 1, -1, 8388607, -8388608, 256, -256, 42],
        [5, 5, 5, 5, 5, 5, 5, 5],
      ]);
      expect(decoder.droppedFrames, 0);
    });

    test('counts frames lost in transit from the counter', () {
      final decoder = EegFrameDecoder();
      decoder.add(frame(254, List.filled(8, 0)));
      decoder.add(frame(2, List.filled(8, 0))); // 255, 0 and 1 were lost
      expect(decoder.droppedFrames, 3);
    });

    test('headset source records the asked duration from the byte stream', () async {
      final gateway = _FakeHeadsetGateway(_connected);
      final source = HeadsetEegSource(gateway, connection: gateway.changes);
      final recording = source.record(
        const Duration(seconds: 1),
        channelCount: 8,
        sampleRateHz: 250,
      );
      for (var i = 0; i < 260; i++) {
        gateway.sendEeg(frame(i & 0xFF, List.filled(8, i)));
      }
      final result = await recording;
      expect(result.channels, hasLength(8));
      expect(result.channels.first, hasLength(250));
      expect(result.channels.first.take(3), [0, 1, 2]);
    });

    test('headset source reports when no data arrives', () async {
      final gateway = _FakeHeadsetGateway(_connected);
      final source = HeadsetEegSource(
        gateway,
        firstDataTimeout: const Duration(milliseconds: 10),
      );
      await expectLater(
        source.record(
          const Duration(seconds: 1),
          channelCount: 8,
          sampleRateHz: 250,
        ),
        throwsA(isA<EegRecordingException>()),
      );
    });
  });
}

Widget _screen(
  CalibrationRepository repository,
  _FakeHeadsetGateway gateway,
) => MaterialApp(
  home: CalibrationScreen(
    gateway: gateway,
    returnToExistingHome: true,
    repository: repository,
    eegSource: SimulatedEegSource(waitForRecording: false),
  ),
);

class _RecordedSample {
  const _RecordedSample(this.word, this.channels);
  final String word;
  final List<List<int>> channels;
}

class _FakeCalibrationRepository implements CalibrationRepository {
  _FakeCalibrationRepository({this.failStartOnce = false});

  bool failStartOnce;
  String? startedWith;
  var startCount = 0;
  final samples = <_RecordedSample>[];
  var completed = false;

  CalibrationProgress _progress() => CalibrationProgress(
    sessionId: 1,
    status: completed ? 'completed' : 'in_progress',
    words: _words,
    recordedSamples: samples.length,
    totalSamples: _words.length,
    sampleRateHz: 250,
    channelCount: 8,
    nextPrompt: samples.length < _words.length && !completed
        ? CalibrationPrompt(word: _words[samples.length], repetition: 1)
        : null,
  );

  @override
  Future<CalibrationProgress> start({
    String? deviceName,
    String signalSource = 'headset',
  }) async {
    if (failStartOnce) {
      failStartOnce = false;
      throw const AuthApiException('Server is down');
    }
    startCount++;
    startedWith = deviceName;
    return _progress();
  }

  @override
  Future<CalibrationProgress> recordSample(
    int sessionId,
    String word,
    List<List<int>> channels, {
    int droppedFrames = 0,
  }) async {
    samples.add(_RecordedSample(word, channels));
    return _progress();
  }

  @override
  Future<CalibrationProgress> complete(int sessionId) async {
    completed = true;
    return _progress();
  }

  @override
  Future<bool> isCalibrated() async => completed;
}

class _FakeHeadsetGateway implements HeadsetBluetoothGateway, HeadsetEegStream {
  _FakeHeadsetGateway(this._snapshot);

  HeadsetSnapshot _snapshot;
  final _changes = StreamController<HeadsetSnapshot>.broadcast(sync: true);
  final _eeg = StreamController<List<int>>.broadcast(sync: true);

  void emit(HeadsetSnapshot value) {
    _snapshot = value;
    _changes.add(value);
  }

  void sendEeg(List<int> bytes) => _eeg.add(bytes);

  @override
  HeadsetSnapshot get snapshot => _snapshot;

  @override
  Stream<HeadsetSnapshot> get changes => _changes.stream;

  @override
  bool get hasEegStream => _snapshot.isConnected;

  @override
  Stream<List<int>> get eegBytes => _eeg.stream;

  @override
  Future<void> initialize() async {}

  @override
  Future<void> scan() async {}

  @override
  void selectDevice(String? deviceId) {}

  @override
  Future<void> connectSelected() async {}

  @override
  Future<void> reconnect() async {}

  @override
  Future<bool> openBluetoothSettings() async => false;

  @override
  void dispose() {}
}
