import 'dart:async';

import 'package:flutter/material.dart';

import '../app_preferences.dart';
import '../bluetooth/headset_bluetooth.dart';
import '../design_tokens.dart';
import 'eeg_models.dart';
import 'eeg_processing_screen.dart';
import 'eeg_services.dart';
import 'eeg_ui.dart';

/// EEG Session / Recording: status, timer, live signal and Finish button.
class EegSessionScreen extends StatefulWidget {
  const EegSessionScreen({required this.services, super.key});

  final EegServices services;

  static const minimumDuration = Duration(seconds: 3);
  static const maximumDuration = Duration(seconds: 30);

  @override
  State<EegSessionScreen> createState() => _EegSessionScreenState();
}

class _EegSessionScreenState extends State<EegSessionScreen> {
  static const _visibleSamples = 500;

  final List<double> _recorded = [];
  List<double> _live = const [];
  StreamSubscription<List<double>>? _signal;
  StreamSubscription<HeadsetSnapshot>? _headsetChanges;
  late HeadsetSnapshot _headset;
  Timer? _ticker;
  DateTime? _startedAt;
  Duration _elapsed = Duration.zero;
  bool _recording = false;
  bool _finishing = false;
  String? _error;

  EegServices get _services => widget.services;

  bool get _canStart =>
      !_services.engine.requiresHeadset || _headset.isConnected;

  @override
  void initState() {
    super.initState();
    _headset = _services.gateway.snapshot;
    _headsetChanges = _services.gateway.changes.listen(_headsetChanged);
  }

  void _headsetChanged(HeadsetSnapshot snapshot) {
    if (!mounted) return;
    setState(() => _headset = snapshot);
    if (_recording &&
        _services.engine.requiresHeadset &&
        !snapshot.isConnected) {
      _stopWithError(
        eegT(
          context,
          'The headset disconnected, so the recording stopped.',
          'انقطع اتصال السماعة فتوقف التسجيل.',
        ),
      );
    }
  }

  void _start() {
    if (_recording || !_canStart) return;
    _recorded.clear();
    _startedAt = DateTime.now();
    setState(() {
      _recording = true;
      _finishing = false;
      _error = null;
      _elapsed = Duration.zero;
      _live = const [];
    });
    _signal = _services.engine.startRecording().listen(
      _onSamples,
      onError: (Object error) => _stopWithError(error.toString()),
    );
    _ticker = Timer.periodic(const Duration(milliseconds: 250), (_) => _tick());
  }

  void _onSamples(List<double> batch) {
    _recorded.addAll(batch);
    if (!mounted) return;
    final from = _recorded.length > _visibleSamples
        ? _recorded.length - _visibleSamples
        : 0;
    setState(() => _live = _recorded.sublist(from));
  }

  void _tick() {
    final startedAt = _startedAt;
    if (startedAt == null || !mounted) return;
    setState(() => _elapsed = DateTime.now().difference(startedAt));
    if (_elapsed >= EegSessionScreen.maximumDuration) _finish();
  }

  Future<void> _stopStreams() async {
    _ticker?.cancel();
    _ticker = null;
    await _signal?.cancel();
    _signal = null;
    await _services.engine.stopRecording();
  }

  Future<void> _stopWithError(String message) async {
    await _stopStreams();
    if (!mounted) return;
    setState(() {
      _recording = false;
      _error = message;
    });
  }

  Future<void> _finish() async {
    if (!_recording || _finishing) return;
    setState(() => _finishing = true);
    final startedAt = _startedAt ?? DateTime.now();
    final duration = DateTime.now().difference(startedAt);
    await _stopStreams();
    _recording = false;
    if (!mounted) return;
    Navigator.of(context).pushReplacement(
      MaterialPageRoute<void>(
        builder: (_) => EegProcessingScreen(
          services: _services,
          signal: List<double>.of(_recorded),
          startedAt: startedAt,
          duration: duration,
        ),
      ),
    );
  }

  @override
  void dispose() {
    _ticker?.cancel();
    _signal?.cancel();
    _headsetChanges?.cancel();
    if (_recording) _services.engine.stopRecording();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    final remaining = EegSessionScreen.minimumDuration - _elapsed;
    final canFinish = _recording && !_finishing && remaining <= Duration.zero;
    final secondary = TextStyle(color: palette.secondaryText, fontSize: 12.5);

    return EegPage(
      title: eegT(context, 'EEG session', 'جلسة EEG'),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          if (_services.engine.isDemo) ...[
            const EegDemoNotice(),
            const SizedBox(height: 14),
          ],
          _HeadsetStatusRow(
            snapshot: _headset,
            headsetRequired: _services.engine.requiresHeadset,
          ),
          const SizedBox(height: 14),
          EegCard(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                Row(
                  children: [
                    _StatusDot(active: _recording),
                    const SizedBox(width: 8),
                    Text(
                      _recording
                          ? eegT(context, 'Recording', 'جارٍ التسجيل')
                          : eegT(context, 'Ready', 'جاهز'),
                      key: const Key('eeg_recording_status'),
                      style: TextStyle(
                        color: palette.primaryText,
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const Spacer(),
                    Text(
                      formatEegDuration(_elapsed),
                      key: const Key('eeg_timer'),
                      style: TextStyle(
                        color: palette.primaryText,
                        fontSize: 22,
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                  ],
                ),
                const SizedBox(height: 12),
                EegWaveform(
                  key: const Key('eeg_live_waveform'),
                  samples: _live,
                ),
                const SizedBox(height: 8),
                Text(
                  _recording
                      ? eegT(context, 'Live EEG signal', 'إشارة EEG مباشرة')
                      : eegT(
                          context,
                          'The signal appears here when recording starts.',
                          'تظهر الإشارة هنا عند بدء التسجيل.',
                        ),
                  style: secondary,
                ),
              ],
            ),
          ),
          const SizedBox(height: 18),
          Text(
            _recording
                ? eegT(
                    context,
                    'Focus on the word you want to say',
                    'ركّز على الكلمة التي تريد قولها',
                  )
                : eegT(context, 'Get ready', 'استعد'),
            textAlign: TextAlign.center,
            style: TextStyle(
              color: palette.primaryText,
              fontSize: 17,
              fontWeight: FontWeight.w700,
            ),
          ),
          const SizedBox(height: 4),
          Text(
            _recording
                ? eegT(
                    context,
                    'Stay relaxed and still. Tap Finish when you are done.',
                    'ابقَ هادئاً وثابتاً. اضغط إنهاء عندما تنتهي.',
                  )
                : eegT(
                    context,
                    'Sit comfortably, relax, and avoid moving or blinking a lot while recording.',
                    'اجلس بشكل مريح واسترخِ، وتجنب الحركة أو كثرة الرمش أثناء التسجيل.',
                  ),
            textAlign: TextAlign.center,
            style: TextStyle(color: palette.secondaryText),
          ),
          if (_error != null) ...[
            const SizedBox(height: 12),
            Text(
              _error!,
              key: const Key('eeg_session_error'),
              textAlign: TextAlign.center,
              style: TextStyle(color: Colors.red.shade700),
            ),
          ],
          const SizedBox(height: 22),
          if (!_recording)
            FilledButton.icon(
              key: const Key('eeg_start_button'),
              onPressed: _canStart ? _start : null,
              icon: const Icon(Icons.fiber_manual_record_rounded),
              label: Text(
                _error == null
                    ? eegT(context, 'Start recording', 'بدء التسجيل')
                    : eegT(context, 'Start again', 'ابدأ من جديد'),
              ),
            )
          else
            FilledButton.icon(
              key: const Key('eeg_finish_button'),
              onPressed: canFinish ? _finish : null,
              icon: _finishing
                  ? const SizedBox.square(
                      dimension: 18,
                      child: CircularProgressIndicator(
                        strokeWidth: 2,
                        color: Colors.white,
                      ),
                    )
                  : const Icon(Icons.stop_rounded),
              label: Text(
                canFinish || _finishing
                    ? eegT(context, 'Finish and analyze', 'إنهاء وتحليل')
                    : eegT(
                        context,
                        'Keep focusing… ${(remaining.inMilliseconds / 1000).ceil()}s',
                        'استمر في التركيز… ${(remaining.inMilliseconds / 1000).ceil()} ث',
                      ),
              ),
            ),
          if (!_recording && !_canStart) ...[
            const SizedBox(height: 8),
            Text(
              eegT(
                context,
                'Connect your headset from Home (Manage) to start.',
                'صِل السماعة من الشاشة الرئيسية (إدارة) للبدء.',
              ),
              textAlign: TextAlign.center,
              style: secondary,
            ),
          ],
          const SizedBox(height: 10),
          Text(
            eegT(
              context,
              'Recording stops automatically after 30 seconds.',
              'يتوقف التسجيل تلقائياً بعد 30 ثانية.',
            ),
            textAlign: TextAlign.center,
            style: secondary,
          ),
        ],
      ),
    );
  }
}

class _StatusDot extends StatelessWidget {
  const _StatusDot({required this.active});
  final bool active;

  @override
  Widget build(BuildContext context) => Container(
    width: 11,
    height: 11,
    decoration: BoxDecoration(
      shape: BoxShape.circle,
      color: active
          ? Colors.red.shade600
          : MindSpeakPalette.of(context).border,
    ),
  );
}

/// Shows the real BLE status from Menna's headset gateway.
class _HeadsetStatusRow extends StatelessWidget {
  const _HeadsetStatusRow({
    required this.snapshot,
    required this.headsetRequired,
  });

  final HeadsetSnapshot snapshot;
  final bool headsetRequired;

  @override
  Widget build(BuildContext context) {
    final connected = snapshot.isConnected;
    String? name;
    for (final device in snapshot.devices) {
      if (device.id == snapshot.selectedDeviceId) name = device.name;
    }
    final String text;
    final Color color;
    if (connected) {
      text = '${name ?? eegT(context, 'Headset', 'السماعة')} · '
          '${eegT(context, 'Connected', 'متصلة')}';
      color = green;
    } else if (headsetRequired) {
      text = eegT(context, 'Headset not connected', 'السماعة غير متصلة');
      color = Colors.red.shade700;
    } else {
      text = eegT(
        context,
        'Headset not connected · demo signal is used',
        'السماعة غير متصلة · يتم استخدام إشارة تجريبية',
      );
      color = MindSpeakPalette.of(context).secondaryText;
    }
    return EegCard(
      padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 10),
      child: Row(
        children: [
          Icon(
            connected
                ? Icons.bluetooth_connected_rounded
                : Icons.bluetooth_disabled_rounded,
            color: color,
            size: 20,
          ),
          const SizedBox(width: 10),
          Expanded(
            child: Text(
              text,
              key: const Key('eeg_headset_status'),
              style: TextStyle(color: color, fontWeight: FontWeight.w600),
            ),
          ),
        ],
      ),
    );
  }
}
