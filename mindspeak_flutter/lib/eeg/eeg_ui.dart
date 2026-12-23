import 'dart:math' as math;

import 'package:flutter/material.dart';

import '../animated_waves.dart';
import '../app_preferences.dart';
import '../design_tokens.dart';
import 'eeg_models.dart';

/// English / Arabic text, the same way the Home screen does it.
String eegT(BuildContext context, String en, String ar) =>
    Localizations.localeOf(context).languageCode == 'ar' ? ar : en;

/// Page frame for the EEG screens: same look as Home's inner pages.
class EegPage extends StatelessWidget {
  const EegPage({
    required this.title,
    required this.child,
    this.actions = const [],
    super.key,
  });

  final String title;
  final Widget child;
  final List<Widget> actions;

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    return Scaffold(
      backgroundColor: palette.background,
      appBar: AppBar(
        backgroundColor: palette.background,
        foregroundColor: palette.primaryText,
        title: Text(
          title,
          style: TextStyle(
            color: palette.primaryText,
            fontWeight: FontWeight.w700,
          ),
        ),
        actions: actions,
      ),
      body: WavesBackground(
        child: SafeArea(
          child: Center(
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 760),
              child: SingleChildScrollView(
                padding: const EdgeInsets.fromLTRB(22, 6, 22, 24),
                child: child,
              ),
            ),
          ),
        ),
      ),
    );
  }
}

/// White rounded card with the app's border colour.
class EegCard extends StatelessWidget {
  const EegCard({
    required this.child,
    this.padding = const EdgeInsets.all(18),
    this.color,
    super.key,
  });

  final Widget child;
  final EdgeInsetsGeometry padding;
  final Color? color;

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    return DecoratedBox(
      decoration: BoxDecoration(
        color: color ?? palette.surface,
        borderRadius: BorderRadius.circular(16),
        border: Border.all(color: palette.border),
      ),
      child: Padding(padding: padding, child: child),
    );
  }
}

/// Small grey section title, like "QUICK PHRASES" on Home.
class EegLabel extends StatelessWidget {
  const EegLabel(this.text, {super.key});
  final String text;

  @override
  Widget build(BuildContext context) => Text(
    text,
    style: TextStyle(
      color: MindSpeakPalette.of(context).secondaryText,
      fontSize: 12,
      fontWeight: FontWeight.w700,
    ),
  );
}

/// Tells the user that the signal and word are simulated for now.
class EegDemoNotice extends StatelessWidget {
  const EegDemoNotice({super.key});

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    return EegCard(
      key: const Key('eeg_demo_notice'),
      color: palette.softSurface,
      padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 12),
      child: Row(
        children: [
          Icon(Icons.science_outlined, color: palette.primaryText, size: 20),
          const SizedBox(width: 10),
          Expanded(
            child: Text(
              eegT(
                context,
                'Demo mode: the signal and the predicted word are simulated until the EEG headset data and AI model are connected.',
                'وضع تجريبي: الإشارة والكلمة المتوقعة محاكاة إلى أن يتم ربط بيانات سماعة EEG ونموذج الذكاء الاصطناعي.',
              ),
              style: TextStyle(color: palette.primaryText, fontSize: 12.5),
            ),
          ),
        ],
      ),
    );
  }
}

/// Draws an EEG trace from a list of samples.
class EegWaveform extends StatelessWidget {
  const EegWaveform({
    required this.samples,
    this.height = 150,
    this.color = blue,
    super.key,
  });

  final List<double> samples;
  final double height;
  final Color color;

  @override
  Widget build(BuildContext context) => SizedBox(
    height: height,
    width: double.infinity,
    child: RepaintBoundary(
      child: CustomPaint(
        painter: _WaveformPainter(
          samples: samples,
          color: color,
          grid: MindSpeakPalette.of(context).border,
        ),
      ),
    ),
  );
}

class _WaveformPainter extends CustomPainter {
  _WaveformPainter({
    required this.samples,
    required this.color,
    required this.grid,
  });

  final List<double> samples;
  final Color color;
  final Color grid;

  @override
  void paint(Canvas canvas, Size size) {
    final gridPaint = Paint()
      ..color = grid
      ..strokeWidth = 1;
    for (var i = 1; i < 4; i++) {
      final y = size.height * i / 4;
      canvas.drawLine(Offset(0, y), Offset(size.width, y), gridPaint);
    }
    if (samples.length < 2) return;

    var peak = 0.0;
    for (final value in samples) {
      peak = math.max(peak, value.abs());
    }
    if (peak == 0) peak = 1;
    final middle = size.height / 2;
    final scale = (size.height / 2 - 6) / peak;

    final path = Path();
    for (var i = 0; i < samples.length; i++) {
      final x = size.width * i / (samples.length - 1);
      final y = middle - samples[i] * scale;
      if (i == 0) {
        path.moveTo(x, y);
      } else {
        path.lineTo(x, y);
      }
    }
    canvas.drawPath(
      path,
      Paint()
        ..color = color
        ..style = PaintingStyle.stroke
        ..strokeWidth = 1.6
        ..strokeJoin = StrokeJoin.round,
    );
  }

  @override
  bool shouldRepaint(_WaveformPainter oldDelegate) =>
      oldDelegate.samples != samples ||
      oldDelegate.color != color ||
      oldDelegate.grid != grid;
}

/// Confidence percentage with a coloured bar (or a note when not provided).
class EegConfidence extends StatelessWidget {
  const EegConfidence({required this.confidence, super.key});
  final double? confidence;

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    final value = confidence;
    if (value == null) {
      return Text(
        eegT(
          context,
          'Confidence not provided by the AI',
          'لم يحدد الذكاء الاصطناعي نسبة الثقة',
        ),
        style: TextStyle(color: palette.secondaryText, fontSize: 13),
      );
    }
    final low = value < lowConfidenceThreshold;
    final barColor = low ? Colors.orange.shade700 : green;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        Row(
          children: [
            Text(
              eegT(context, 'Confidence', 'نسبة الثقة'),
              style: TextStyle(color: palette.secondaryText, fontSize: 13),
            ),
            const Spacer(),
            Text(
              formatConfidence(value),
              key: const Key('eeg_confidence_value'),
              style: TextStyle(
                color: barColor,
                fontWeight: FontWeight.w700,
                fontSize: 15,
              ),
            ),
          ],
        ),
        const SizedBox(height: 6),
        LinearProgressIndicator(
          value: value.clamp(0.0, 1.0),
          minHeight: 8,
          borderRadius: BorderRadius.circular(99),
          color: barColor,
          backgroundColor: palette.softSurface,
        ),
      ],
    );
  }
}

/// "Label ........ value" row used on the details screen.
class EegInfoRow extends StatelessWidget {
  const EegInfoRow({required this.label, required this.value, super.key});
  final String label;
  final String value;

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 6),
      child: Row(
        children: [
          Text(label, style: TextStyle(color: palette.secondaryText)),
          const SizedBox(width: 12),
          Expanded(
            child: Text(
              value,
              textAlign: TextAlign.end,
              style: TextStyle(
                color: palette.primaryText,
                fontWeight: FontWeight.w600,
              ),
            ),
          ),
        ],
      ),
    );
  }
}

/// The entry card at the bottom of Home.
class EegHomeCard extends StatelessWidget {
  const EegHomeCard({required this.onStart, required this.onHistory, super.key});

  final VoidCallback onStart;
  final VoidCallback onHistory;

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    return EegCard(
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Row(
            children: [
              CircleAvatar(
                backgroundColor: soft,
                child: Icon(Icons.psychology_rounded, color: navy),
              ),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      eegT(context, 'Speak with your mind', 'تحدّث بعقلك'),
                      style: TextStyle(
                        color: palette.primaryText,
                        fontWeight: FontWeight.w700,
                        fontSize: 16,
                      ),
                    ),
                    const SizedBox(height: 2),
                    Text(
                      eegT(
                        context,
                        'Record your brain signals and let the AI predict your word.',
                        'سجّل إشارات دماغك ودع الذكاء الاصطناعي يتوقع كلمتك.',
                      ),
                      style: TextStyle(
                        color: palette.secondaryText,
                        fontSize: 12.5,
                      ),
                    ),
                  ],
                ),
              ),
            ],
          ),
          const SizedBox(height: 14),
          FilledButton.icon(
            key: const Key('start_eeg_session_button'),
            onPressed: onStart,
            icon: const Icon(Icons.play_arrow_rounded),
            label: Text(eegT(context, 'Start new session', 'بدء جلسة جديدة')),
          ),
          const SizedBox(height: 4),
          TextButton.icon(
            key: const Key('eeg_history_button'),
            onPressed: onHistory,
            icon: const Icon(Icons.timeline_rounded),
            label: Text(eegT(context, 'Session history', 'سجل الجلسات')),
          ),
        ],
      ),
    );
  }
}
