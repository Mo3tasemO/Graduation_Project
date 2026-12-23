import 'package:flutter/material.dart';

import '../app_preferences.dart';
import '../design_tokens.dart';
import 'eeg_models.dart';
import 'eeg_result_screen.dart';
import 'eeg_services.dart';
import 'eeg_session_screen.dart';
import 'eeg_ui.dart';

/// History: saved sessions, newest first. Tap one to open its details.
class EegHistoryScreen extends StatefulWidget {
  const EegHistoryScreen({required this.services, super.key});

  final EegServices services;

  @override
  State<EegHistoryScreen> createState() => _EegHistoryScreenState();
}

class _EegHistoryScreenState extends State<EegHistoryScreen> {
  late Future<List<EegSession>> _sessions;

  @override
  void initState() {
    super.initState();
    _sessions = widget.services.repository.loadSessions();
  }

  void _reload() => setState(() {
    _sessions = widget.services.repository.loadSessions();
  });

  Future<void> _open(EegSession session) async {
    final deleted = await Navigator.of(context).push<bool>(
      MaterialPageRoute<bool>(
        builder: (_) => EegSessionDetailsScreen(
          services: widget.services,
          session: session,
        ),
      ),
    );
    if (deleted == true && mounted) _reload();
  }

  Future<void> _clear() async {
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(eegT(context, 'Clear session history?', 'مسح سجل الجلسات؟')),
        content: Text(
          eegT(
            context,
            'This removes all of your saved EEG sessions from this device.',
            'سيؤدي ذلك إلى حذف كل جلسات EEG المحفوظة من هذا الجهاز.',
          ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(false),
            child: Text(eegT(context, 'Cancel', 'إلغاء')),
          ),
          FilledButton(
            onPressed: () => Navigator.of(context).pop(true),
            style: FilledButton.styleFrom(minimumSize: const Size(0, 44)),
            child: Text(eegT(context, 'Clear history', 'مسح السجل')),
          ),
        ],
      ),
    );
    if (confirmed != true || !mounted) return;
    try {
      await widget.services.repository.clear();
    } catch (_) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(
              eegT(context, 'History could not be cleared.', 'تعذر مسح السجل.'),
            ),
          ),
        );
      }
    }
    if (mounted) _reload();
  }

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    return EegPage(
      title: eegT(context, 'Session history', 'سجل الجلسات'),
      actions: [
        IconButton(
          tooltip: eegT(context, 'Clear session history', 'مسح سجل الجلسات'),
          onPressed: _clear,
          icon: Icon(
            Icons.delete_sweep_outlined,
            color: palette.primaryText,
          ),
        ),
      ],
      child: FutureBuilder<List<EegSession>>(
        future: _sessions,
        builder: (context, snapshot) {
          if (snapshot.connectionState == ConnectionState.waiting) {
            return const Padding(
              padding: EdgeInsets.only(top: 60),
              child: Center(child: CircularProgressIndicator()),
            );
          }
          if (snapshot.hasError) {
            return Padding(
              padding: const EdgeInsets.only(top: 60),
              child: Text(
                eegT(
                  context,
                  'Session history could not be loaded.',
                  'تعذر تحميل سجل الجلسات.',
                ),
                textAlign: TextAlign.center,
              ),
            );
          }
          final sessions = snapshot.data ?? const <EegSession>[];
          if (sessions.isEmpty) return _empty(context);
          return Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              EegLabel(
                eegT(
                  context,
                  'SAVED SESSIONS (${sessions.length})',
                  'الجلسات المحفوظة (${sessions.length})',
                ),
              ),
              const SizedBox(height: 10),
              for (final session in sessions)
                Padding(
                  padding: const EdgeInsets.only(bottom: 10),
                  child: _SessionTile(
                    session: session,
                    onTap: () => _open(session),
                  ),
                ),
            ],
          );
        },
      ),
    );
  }

  Widget _empty(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        const SizedBox(height: 60),
        Icon(Icons.timeline_rounded, size: 60, color: palette.secondaryText),
        const SizedBox(height: 14),
        Text(
          eegT(context, 'No saved sessions yet', 'لا توجد جلسات محفوظة بعد'),
          key: const Key('eeg_history_empty'),
          textAlign: TextAlign.center,
          style: TextStyle(
            color: palette.primaryText,
            fontSize: 18,
            fontWeight: FontWeight.w700,
          ),
        ),
        const SizedBox(height: 6),
        Text(
          eegT(
            context,
            'Finish a session and tap Save result to keep it here.',
            'أنهِ جلسة واضغط حفظ النتيجة لتظهر هنا.',
          ),
          textAlign: TextAlign.center,
          style: TextStyle(color: palette.secondaryText),
        ),
        const SizedBox(height: 22),
        FilledButton.icon(
          onPressed: () => Navigator.of(context).pushReplacement(
            MaterialPageRoute<void>(
              builder: (_) => EegSessionScreen(services: widget.services),
            ),
          ),
          icon: const Icon(Icons.play_arrow_rounded),
          label: Text(eegT(context, 'Start new session', 'بدء جلسة جديدة')),
        ),
      ],
    );
  }
}

class _SessionTile extends StatelessWidget {
  const _SessionTile({required this.session, required this.onTap});

  final EegSession session;
  final VoidCallback onTap;

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    final confidence = session.confidence;
    return Card(
      margin: EdgeInsets.zero,
      elevation: 0,
      color: palette.surface,
      clipBehavior: Clip.antiAlias,
      shape: RoundedRectangleBorder(
        borderRadius: BorderRadius.circular(16),
        side: BorderSide(color: palette.border),
      ),
      child: ListTile(
        onTap: onTap,
        contentPadding: const EdgeInsets.symmetric(horizontal: 14, vertical: 4),
        leading: const CircleAvatar(
          backgroundColor: soft,
          child: Icon(Icons.psychology_rounded, color: navy),
        ),
        title: Text(
          session.word,
          style: TextStyle(
            color: palette.primaryText,
            fontWeight: FontWeight.w700,
          ),
        ),
        subtitle: Text(
          '${formatEegDate(session.startedAt)} · '
          '${formatEegDuration(session.duration)}'
          '${session.isDemo ? ' · ${eegT(context, 'Demo', 'تجريبي')}' : ''}',
          style: TextStyle(color: palette.secondaryText, fontSize: 12),
        ),
        trailing: Row(
          mainAxisSize: MainAxisSize.min,
          children: [
            if (confidence != null)
              Text(
                formatConfidence(confidence),
                style: TextStyle(
                  color: session.isLowConfidence
                      ? Colors.orange.shade700
                      : green,
                  fontWeight: FontWeight.w700,
                ),
              ),
            Icon(Icons.chevron_right_rounded, color: palette.secondaryText),
          ],
        ),
      ),
    );
  }
}

/// Session Details: date, duration, word, confidence and the EEG graph.
/// Pops with `true` when the session was deleted.
class EegSessionDetailsScreen extends StatelessWidget {
  const EegSessionDetailsScreen({
    required this.services,
    required this.session,
    super.key,
  });

  final EegServices services;
  final EegSession session;

  Future<void> _delete(BuildContext context) async {
    final confirmed = await showDialog<bool>(
      context: context,
      builder: (dialogContext) => AlertDialog(
        title: Text(eegT(dialogContext, 'Delete this session?', 'حذف هذه الجلسة؟')),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(dialogContext).pop(false),
            child: Text(eegT(dialogContext, 'Cancel', 'إلغاء')),
          ),
          FilledButton(
            onPressed: () => Navigator.of(dialogContext).pop(true),
            style: FilledButton.styleFrom(minimumSize: const Size(0, 44)),
            child: Text(eegT(dialogContext, 'Delete', 'حذف')),
          ),
        ],
      ),
    );
    if (confirmed != true || !context.mounted) return;
    try {
      await services.repository.deleteSession(session.id);
      if (context.mounted) Navigator.of(context).pop(true);
    } catch (_) {
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(
              eegT(context, 'Session could not be deleted.', 'تعذر حذف الجلسة.'),
            ),
          ),
        );
      }
    }
  }

  @override
  Widget build(BuildContext context) {
    final palette = MindSpeakPalette.of(context);
    return EegPage(
      title: eegT(context, 'Session details', 'تفاصيل الجلسة'),
      actions: [
        IconButton(
          key: const Key('eeg_delete_session_button'),
          tooltip: eegT(context, 'Delete session', 'حذف الجلسة'),
          onPressed: () => _delete(context),
          icon: Icon(Icons.delete_outline_rounded, color: palette.primaryText),
        ),
      ],
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          EegCard(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                Text(
                  eegT(context, 'Predicted word', 'الكلمة المتوقعة'),
                  textAlign: TextAlign.center,
                  style: TextStyle(color: palette.secondaryText),
                ),
                const SizedBox(height: 4),
                Text(
                  session.word,
                  key: const Key('eeg_details_word'),
                  textAlign: TextAlign.center,
                  style: TextStyle(
                    color: palette.primaryText,
                    fontSize: 34,
                    fontWeight: FontWeight.w800,
                    letterSpacing: 1.2,
                  ),
                ),
                const SizedBox(height: 16),
                EegConfidence(confidence: session.confidence),
              ],
            ),
          ),
          const SizedBox(height: 14),
          EegCard(
            padding: const EdgeInsets.symmetric(horizontal: 18, vertical: 10),
            child: Column(
              children: [
                EegInfoRow(
                  label: eegT(context, 'Date and time', 'التاريخ والوقت'),
                  value: formatEegDate(session.startedAt),
                ),
                EegInfoRow(
                  label: eegT(context, 'Duration', 'المدة'),
                  value: formatEegDuration(session.duration),
                ),
                EegInfoRow(
                  label: eegT(context, 'Source', 'المصدر'),
                  value: session.isDemo
                      ? eegT(context, 'Demo (simulated)', 'تجريبي (محاكاة)')
                      : eegT(context, 'EEG headset', 'سماعة EEG'),
                ),
              ],
            ),
          ),
          const SizedBox(height: 14),
          EegCard(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.stretch,
              children: [
                EegLabel(eegT(context, 'EEG SIGNAL', 'إشارة EEG')),
                const SizedBox(height: 8),
                if (session.signal.length < 2)
                  Text(
                    eegT(
                      context,
                      'No signal data was saved for this session.',
                      'لم يتم حفظ بيانات إشارة لهذه الجلسة.',
                    ),
                    style: TextStyle(color: palette.secondaryText),
                  )
                else
                  EegWaveform(samples: session.signal, height: 160),
              ],
            ),
          ),
          const SizedBox(height: 20),
          EegSpeakButton(services: services, word: session.word),
        ],
      ),
    );
  }
}
