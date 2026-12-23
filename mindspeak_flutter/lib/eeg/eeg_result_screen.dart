import 'package:flutter/material.dart';

import '../app_preferences.dart';
import 'eeg_history_screen.dart';
import 'eeg_models.dart';
import 'eeg_services.dart';
import 'eeg_session_screen.dart';
import 'eeg_ui.dart';

/// AI Result: predicted word, confidence, Speak, Save, Try again.
class EegResultScreen extends StatefulWidget {
  const EegResultScreen({
    required this.services,
    required this.session,
    super.key,
  });

  final EegServices services;
  final EegSession session;

  @override
  State<EegResultScreen> createState() => _EegResultScreenState();
}

class _EegResultScreenState extends State<EegResultScreen> {
  bool _saving = false;
  bool _saved = false;

  EegSession get _session => widget.session;

  Future<void> _save() async {
    setState(() => _saving = true);
    try {
      await widget.services.repository.saveSession(_session);
      if (!mounted) return;
      setState(() => _saved = true);
      _snack(eegT(context, 'Session saved to history.', 'تم حفظ الجلسة في السجل.'));
    } catch (_) {
      if (mounted) {
        _snack(
          eegT(
            context,
            'The session could not be saved. Please try again.',
            'تعذر حفظ الجلسة. حاول مرة أخرى.',
          ),
        );
      }
    } finally {
      if (mounted) setState(() => _saving = false);
    }
  }

  void _snack(String text) => ScaffoldMessenger.of(context)
    ..hideCurrentSnackBar()
    ..showSnackBar(SnackBar(content: Text(text)));

  void _tryAgain() {
    widget.services.speech.stop();
    Navigator.of(context).pushReplacement(
      MaterialPageRoute<void>(
        builder: (_) => EegSessionScreen(services: widget.services),
      ),
    );
  }

  void _openHistory() {
    Navigator.of(context).pushReplacement(
      MaterialPageRoute<void>(
        builder: (_) => EegHistoryScreen(services: widget.services),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    return EegPage(
      title: eegT(context, 'AI result', 'نتيجة الذكاء الاصطناعي'),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          if (_session.isDemo) ...[
            const EegDemoNotice(),
            const SizedBox(height: 14),
          ],
          EegCard(
            padding: const EdgeInsets.fromLTRB(20, 22, 20, 20),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                Text(
                  eegT(context, 'Predicted word', 'الكلمة المتوقعة'),
                  textAlign: TextAlign.center,
                  style: TextStyle(color: palette.secondaryText),
                ),
                const SizedBox(height: 6),
                Text(
                  _session.word,
                  key: const Key('eeg_predicted_word'),
                  textAlign: TextAlign.center,
                  style: TextStyle(
                    color: palette.primaryText,
                    fontSize: 40,
                    fontWeight: FontWeight.w800,
                    letterSpacing: 1.5,
                  ),
                ),
                const SizedBox(height: 20),
                EegConfidence(confidence: _session.confidence),
                if (_session.isLowConfidence) ...[
                  const SizedBox(height: 12),
                  Row(
                    children: [
                      Icon(
                        Icons.warning_amber_rounded,
                        color: Colors.orange.shade700,
                        size: 20,
                      ),
                      const SizedBox(width: 8),
                      Expanded(
                        child: Text(
                          eegT(
                            context,
                            'Low confidence. You may want to try again.',
                            'نسبة الثقة منخفضة. قد ترغب في المحاولة مرة أخرى.',
                          ),
                          key: const Key('eeg_low_confidence'),
                          style: TextStyle(
                            color: Colors.orange.shade800,
                            fontSize: 13,
                          ),
                        ),
                      ),
                    ],
                  ),
                ],
              ],
            ),
          ),
          const SizedBox(height: 14),
          EegCard(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                EegLabel(eegT(context, 'RECORDED SIGNAL', 'الإشارة المسجلة')),
                const SizedBox(height: 8),
                EegWaveform(samples: _session.signal, height: 100),
                const SizedBox(height: 6),
                Text(
                  '${formatEegDate(_session.startedAt)} · '
                  '${formatEegDuration(_session.duration)}',
                  style: TextStyle(
                    color: palette.secondaryText,
                    fontSize: 12.5,
                  ),
                ),
              ],
            ),
          ),
          const SizedBox(height: 20),
          EegSpeakButton(services: widget.services, word: _session.word),
          const SizedBox(height: 10),
          OutlinedButton.icon(
            key: const Key('eeg_save_button'),
            onPressed: _saved || _saving ? null : _save,
            icon: Icon(
              _saved ? Icons.check_rounded : Icons.bookmark_add_outlined,
            ),
            label: Text(
              _saved
                  ? eegT(context, 'Saved', 'تم الحفظ')
                  : eegT(context, 'Save result', 'حفظ النتيجة'),
            ),
            style: OutlinedButton.styleFrom(
              minimumSize: const Size.fromHeight(50),
            ),
          ),
          if (_saved)
            TextButton(
              key: const Key('eeg_view_history_button'),
              onPressed: _openHistory,
              child: Text(
                eegT(context, 'View session history', 'عرض سجل الجلسات'),
              ),
            ),
          const SizedBox(height: 10),
          Row(
            children: [
              Expanded(
                child: OutlinedButton.icon(
                  key: const Key('eeg_try_again_button'),
                  onPressed: _tryAgain,
                  icon: const Icon(Icons.refresh_rounded),
                  label: Text(eegT(context, 'Try again', 'حاول مجدداً')),
                  style: OutlinedButton.styleFrom(
                    minimumSize: const Size.fromHeight(50),
                  ),
                ),
              ),
              const SizedBox(width: 10),
              Expanded(
                child: TextButton(
                  key: const Key('eeg_done_button'),
                  onPressed: () {
                    widget.services.speech.stop();
                    Navigator.of(context).pop();
                  },
                  style: TextButton.styleFrom(
                    minimumSize: const Size.fromHeight(50),
                  ),
                  child: Text(eegT(context, 'Done', 'تم')),
                ),
              ),
            ],
          ),
        ],
      ),
    );
  }
}

/// Speaks the word with Home's speech controller (user's voice settings).
/// Becomes "Stop speaking" while the voice is playing.
class EegSpeakButton extends StatelessWidget {
  const EegSpeakButton({required this.services, required this.word, super.key});

  final EegServices services;
  final String word;

  @override
  Widget build(BuildContext context) => ListenableBuilder(
    listenable: services.speech,
    builder: (context, _) {
      final speech = services.speech;
      if (speech.isSpeaking) {
        return FilledButton.icon(
          key: const Key('eeg_stop_speaking_button'),
          onPressed: speech.stop,
          icon: const Icon(Icons.stop_rounded),
          label: Text(eegT(context, 'Stop speaking', 'إيقاف النطق')),
        );
      }
      return FilledButton.icon(
        key: const Key('eeg_speak_button'),
        // Lower case so the voice reads "yes" as a word, not "Y-E-S".
        onPressed: () => speech.speak(word.toLowerCase()),
        icon: const Icon(Icons.volume_up_rounded),
        label: Text(eegT(context, 'Speak word', 'انطق الكلمة')),
      );
    },
  );
}
