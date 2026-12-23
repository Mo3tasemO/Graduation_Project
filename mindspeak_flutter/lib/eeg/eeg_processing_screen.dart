import 'dart:async';

import 'package:flutter/material.dart';

import '../app_preferences.dart';
import '../design_tokens.dart';
import 'eeg_models.dart';
import 'eeg_result_screen.dart';
import 'eeg_services.dart';
import 'eeg_session_screen.dart';
import 'eeg_ui.dart';

/// Processing: sends the recording to the AI and waits for the word.
class EegProcessingScreen extends StatefulWidget {
  const EegProcessingScreen({
    required this.services,
    required this.signal,
    required this.startedAt,
    required this.duration,
    super.key,
  });

  final EegServices services;
  final List<double> signal;
  final DateTime startedAt;
  final Duration duration;

  static const timeout = Duration(seconds: 30);

  @override
  State<EegProcessingScreen> createState() => _EegProcessingScreenState();
}

class _EegProcessingScreenState extends State<EegProcessingScreen> {
  late final List<double> _preview = downsampleSignal(widget.signal, 300);
  Timer? _stepTimer;
  int _step = 0;
  String? _error;

  @override
  void initState() {
    super.initState();
    _analyze();
  }

  Future<void> _analyze() async {
    _stepTimer?.cancel();
    _step = 0;
    _stepTimer = Timer.periodic(const Duration(milliseconds: 900), (_) {
      if (mounted) setState(() => _step = (_step + 1) % 3);
    });
    final services = widget.services;
    try {
      final prediction = await services.engine
          .analyze(widget.signal)
          .timeout(EegProcessingScreen.timeout);
      if (!mounted) return;
      _stepTimer?.cancel();
      final session = EegSession(
        id: widget.startedAt.microsecondsSinceEpoch.toString(),
        startedAt: widget.startedAt,
        duration: widget.duration,
        word: prediction.word,
        confidence: prediction.confidence,
        signal: downsampleSignal(widget.signal, storedSignalPoints),
        isDemo: services.engine.isDemo,
      );
      Navigator.of(context).pushReplacement(
        MaterialPageRoute<void>(
          builder: (_) => EegResultScreen(services: services, session: session),
        ),
      );
    } on TimeoutException {
      _fail(
        eegT(
          context,
          'The analysis took too long. Please try again.',
          'استغرق التحليل وقتاً طويلاً. حاول مرة أخرى.',
        ),
      );
    } catch (error) {
      _fail(
        error is EegException
            ? error.message
            : eegT(
                context,
                'The signal could not be analyzed. Please try again.',
                'تعذر تحليل الإشارة. حاول مرة أخرى.',
              ),
      );
    }
  }

  void _fail(String message) {
    _stepTimer?.cancel();
    if (!mounted) return;
    setState(() => _error = message);
  }

  void _retry() {
    setState(() => _error = null);
    _analyze();
  }

  void _recordAgain() {
    Navigator.of(context).pushReplacement(
      MaterialPageRoute<void>(
        builder: (_) => EegSessionScreen(services: widget.services),
      ),
    );
  }

  @override
  void dispose() {
    _stepTimer?.cancel();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) => EegPage(
    title: eegT(context, 'Processing', 'المعالجة'),
    child: _error == null ? _buildWaiting(context) : _buildError(context),
  );

  Widget _buildWaiting(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    final steps = [
      eegT(context, 'Cleaning the signal…', 'تنقية الإشارة…'),
      eegT(context, 'Extracting brain patterns…', 'استخراج أنماط الدماغ…'),
      eegT(context, 'Predicting your word…', 'توقع كلمتك…'),
    ];
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        const SizedBox(height: 36),
        Center(
          child: SizedBox.square(
            dimension: 130,
            child: Stack(
              alignment: Alignment.center,
              children: [
                const SizedBox.expand(
                  child: CircularProgressIndicator(strokeWidth: 6),
                ),
                Icon(
                  Icons.psychology_rounded,
                  size: 60,
                  color: palette.primaryText,
                ),
              ],
            ),
          ),
        ),
        const SizedBox(height: 26),
        Text(
          eegT(context, 'Analyzing your brain signals', 'جارٍ تحليل إشارات دماغك'),
          key: const Key('eeg_processing_title'),
          textAlign: TextAlign.center,
          style: TextStyle(
            color: palette.primaryText,
            fontSize: 21,
            fontWeight: FontWeight.w700,
          ),
        ),
        const SizedBox(height: 8),
        AnimatedSwitcher(
          duration: const Duration(milliseconds: 300),
          child: Text(
            steps[_step],
            key: ValueKey(_step),
            textAlign: TextAlign.center,
            style: const TextStyle(color: blue, fontWeight: FontWeight.w600),
          ),
        ),
        const SizedBox(height: 6),
        Text(
          eegT(
            context,
            'This usually takes a few seconds. Please keep the app open.',
            'يستغرق ذلك عادةً بضع ثوانٍ. يرجى إبقاء التطبيق مفتوحاً.',
          ),
          textAlign: TextAlign.center,
          style: TextStyle(color: palette.secondaryText),
        ),
        const SizedBox(height: 28),
        EegCard(
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              EegLabel(eegT(context, 'RECORDED SIGNAL', 'الإشارة المسجلة')),
              const SizedBox(height: 8),
              EegWaveform(
                samples: _preview,
                height: 90,
                color: blue.withValues(alpha: .55),
              ),
              const SizedBox(height: 6),
              Text(
                '${eegT(context, 'Duration', 'المدة')}: '
                '${formatEegDuration(widget.duration)}',
                style: TextStyle(color: palette.secondaryText, fontSize: 12.5),
              ),
            ],
          ),
        ),
      ],
    );
  }

  Widget _buildError(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        const SizedBox(height: 40),
        Icon(Icons.error_outline_rounded, size: 70, color: Colors.red.shade600),
        const SizedBox(height: 18),
        Text(
          eegT(context, 'Analysis failed', 'فشل التحليل'),
          textAlign: TextAlign.center,
          style: TextStyle(
            color: palette.primaryText,
            fontSize: 21,
            fontWeight: FontWeight.w700,
          ),
        ),
        const SizedBox(height: 8),
        Text(
          _error!,
          key: const Key('eeg_processing_error'),
          textAlign: TextAlign.center,
          style: TextStyle(color: palette.secondaryText),
        ),
        const SizedBox(height: 28),
        FilledButton.icon(
          key: const Key('eeg_retry_analysis_button'),
          onPressed: _retry,
          icon: const Icon(Icons.refresh_rounded),
          label: Text(eegT(context, 'Try the analysis again', 'أعد محاولة التحليل')),
        ),
        const SizedBox(height: 10),
        OutlinedButton.icon(
          onPressed: _recordAgain,
          icon: const Icon(Icons.fiber_manual_record_rounded),
          label: Text(eegT(context, 'Record again', 'سجّل مرة أخرى')),
        ),
        const SizedBox(height: 6),
        TextButton(
          onPressed: () => Navigator.of(context).pop(),
          child: Text(eegT(context, 'Back to home', 'العودة للرئيسية')),
        ),
      ],
    );
  }
}
