import 'dart:convert';

import 'package:shared_preferences/shared_preferences.dart';

import 'eeg_models.dart';

/// Where saved EEG sessions are kept.
///
/// Sessions are stored on this device for now. When the backend gets an
/// EEG-sessions endpoint, add an API implementation of this interface and pass
/// it to `HomeScreen(eegRepository: ...)`.
abstract interface class EegSessionRepository {
  /// Newest first.
  Future<List<EegSession>> loadSessions();
  Future<void> saveSession(EegSession session);
  Future<void> deleteSession(String id);
  Future<void> clear();
}

/// Saves sessions on the device with shared_preferences, one list per user.
class LocalEegSessionRepository implements EegSessionRepository {
  LocalEegSessionRepository({String userKey = 'local'})
    : _key = 'mindspeak.eeg_sessions.$userKey';

  static const maxSessions = 100;

  /// Used when the preferences plugin is not available (widget tests).
  static final Map<String, String> _memory = {};

  final String _key;

  SharedPreferencesAsync? get _store {
    try {
      return SharedPreferencesAsync();
    } on StateError {
      return null;
    }
  }

  Future<String?> _read() async {
    final store = _store;
    if (store == null) return _memory[_key];
    try {
      return await store.getString(_key);
    } catch (_) {
      return _memory[_key];
    }
  }

  Future<void> _write(List<EegSession> sessions) async {
    final value = jsonEncode([for (final item in sessions) item.toJson()]);
    _memory[_key] = value;
    final store = _store;
    if (store == null) return;
    await store.setString(_key, value);
  }

  @override
  Future<List<EegSession>> loadSessions() async {
    final raw = await _read();
    if (raw == null || raw.isEmpty) return [];
    final decoded = jsonDecode(raw);
    if (decoded is! List) return [];
    final sessions = <EegSession>[];
    for (final item in decoded) {
      try {
        sessions.add(EegSession.fromJson(Map<String, dynamic>.from(item as Map)));
      } catch (_) {
        // Skip a damaged entry instead of hiding the whole history.
      }
    }
    sessions.sort((a, b) => b.startedAt.compareTo(a.startedAt));
    return sessions;
  }

  @override
  Future<void> saveSession(EegSession session) async {
    final sessions = await loadSessions()
      ..removeWhere((item) => item.id == session.id)
      ..insert(0, session);
    await _write(sessions.take(maxSessions).toList());
  }

  @override
  Future<void> deleteSession(String id) async {
    final sessions = await loadSessions()
      ..removeWhere((item) => item.id == id);
    await _write(sessions);
  }

  @override
  Future<void> clear() => _write(const []);
}
