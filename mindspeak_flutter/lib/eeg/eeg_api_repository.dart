import '../auth_api.dart';
import 'eeg_models.dart';
import 'eeg_session_repository.dart';

/// Saves EEG sessions on the MindSpeak server, so they follow the user's
/// account to any phone.
///
/// Sessions saved on this phone before the server was used are uploaded the
/// first time the history is loaded, then removed from the phone.
class ApiEegSessionRepository implements EegSessionRepository {
  ApiEegSessionRepository({EegSessionRepository? deviceCopy})
    : _deviceCopy = deviceCopy;

  final EegSessionRepository? _deviceCopy;
  bool _uploadedDeviceCopy = false;

  Future<void> _uploadDeviceCopy() async {
    final device = _deviceCopy;
    if (device == null || _uploadedDeviceCopy) return;
    final old = await device.loadSessions();
    for (final session in old) {
      await AuthApi.saveEegSession(session.toJson());
    }
    if (old.isNotEmpty) await device.clear();
    _uploadedDeviceCopy = true;
  }

  @override
  Future<List<EegSession>> loadSessions() async {
    try {
      await _uploadDeviceCopy();
    } catch (_) {
      // Keep them on the phone and try again next time; still show the server list.
    }
    final sessions = <EegSession>[];
    for (final item in await AuthApi.getEegSessions()) {
      try {
        sessions.add(
          EegSession.fromJson(Map<String, dynamic>.from(item as Map)),
        );
      } catch (_) {
        // Skip a damaged entry instead of hiding the whole history.
      }
    }
    sessions.sort((a, b) => b.startedAt.compareTo(a.startedAt));
    return sessions;
  }

  @override
  Future<void> saveSession(EegSession session) =>
      AuthApi.saveEegSession(session.toJson());

  @override
  Future<void> deleteSession(String id) => AuthApi.deleteEegSession(id);

  @override
  Future<void> clear() => AuthApi.clearEegSessions();
}
