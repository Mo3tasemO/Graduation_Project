import 'package:flutter/material.dart';

import 'app_preferences.dart';
import 'auth_api.dart';

String _t(BuildContext context, String english, String arabic) =>
    Localizations.localeOf(context).languageCode == 'ar' ? arabic : english;

/// "http://10.26.166.68:8001/api/v1" → "10.26.166.68:8001", for display.
String serverLabel(String apiUrl) {
  final uri = Uri.tryParse(apiUrl);
  if (uri == null) return apiUrl;
  return uri.hasPort ? '${uri.host}:${uri.port}' : uri.host;
}

/// Lets the user point the app at another MindSpeak server, for example when
/// the laptop running the backend gets a new Wi-Fi address. No rebuild needed.
Future<void> showServerAddressDialog(BuildContext context) =>
    showDialog<void>(context: context, builder: (_) => const _ServerDialog());

class _ServerDialog extends StatefulWidget {
  const _ServerDialog();

  @override
  State<_ServerDialog> createState() => _ServerDialogState();
}

enum _Check { idle, checking, ok, failed, invalid }

class _ServerDialogState extends State<_ServerDialog> {
  late final _controller = TextEditingController(
    text: serverLabel(AuthApi.baseUrl),
  );
  var _check = _Check.idle;

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }

  Future<String?> _test() async {
    final url = AuthApi.normalizeServerAddress(_controller.text);
    if (url == null) {
      setState(() => _check = _Check.invalid);
      return null;
    }
    setState(() => _check = _Check.checking);
    final ok = await AuthApi.checkServer(url);
    if (!mounted) return null;
    setState(() => _check = ok ? _Check.ok : _Check.failed);
    return ok ? url : null;
  }

  Future<void> _save() async {
    final url = await _test();
    if (url == null || !mounted) return;
    final builtIn = url == AuthApi.defaultBaseUrl;
    await MindSpeakPreferences.instance.setServerAddress(builtIn ? null : url);
    if (mounted) Navigator.of(context).pop();
  }

  Future<void> _useBuiltIn() async {
    await MindSpeakPreferences.instance.setServerAddress(null);
    if (mounted) Navigator.of(context).pop();
  }

  @override
  Widget build(BuildContext context) {
    final message = switch (_check) {
      _Check.idle => null,
      _Check.checking => _t(context, 'Checking…', 'جارٍ الفحص…'),
      _Check.ok => _t(
        context,
        'Connected to the MindSpeak server.',
        'تم الاتصال بخادم MindSpeak.',
      ),
      _Check.failed => _t(
        context,
        'No MindSpeak server answered. Check the address, that the backend window is open, and that both devices are on the same network.',
        'لم يرد خادم MindSpeak. تأكد من العنوان وأن نافذة الخادم مفتوحة وأن الجهازين على نفس الشبكة.',
      ),
      _Check.invalid => _t(
        context,
        'Type an address like 192.168.1.3 or https://example.com.',
        'اكتب عنوانًا مثل 192.168.1.3 أو https://example.com.',
      ),
    };
    final busy = _check == _Check.checking;
    return AlertDialog(
      title: Text(_t(context, 'Server address', 'عنوان الخادم')),
      content: Column(
        mainAxisSize: MainAxisSize.min,
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          Text(
            _t(
              context,
              'The address of the computer running the MindSpeak backend. The laptop scripts show it as "This computer\'s Wi-Fi address".',
              'عنوان الكمبيوتر اللي شغال عليه خادم MindSpeak. ملفات اللابتوب بتعرضه تحت "This computer\'s Wi-Fi address".',
            ),
            style: const TextStyle(fontSize: 13),
          ),
          const SizedBox(height: 12),
          TextField(
            key: const Key('server_address_field'),
            controller: _controller,
            keyboardType: TextInputType.url,
            autocorrect: false,
            textDirection: TextDirection.ltr,
            decoration: const InputDecoration(
              labelText: 'IP / URL',
              hintText: '192.168.1.3',
              border: OutlineInputBorder(),
            ),
            onChanged: (_) {
              if (_check != _Check.idle) setState(() => _check = _Check.idle);
            },
            onSubmitted: (_) => _save(),
          ),
          if (message != null) ...[
            const SizedBox(height: 10),
            Text(
              message,
              key: const Key('server_address_message'),
              style: TextStyle(
                fontSize: 13,
                color: _check == _Check.ok
                    ? Colors.green.shade700
                    : _check == _Check.checking
                    ? null
                    : Theme.of(context).colorScheme.error,
              ),
            ),
          ],
          const SizedBox(height: 6),
          Text(
            _t(
              context,
              'Built-in: ${serverLabel(AuthApi.defaultBaseUrl)}',
              'العنوان الأصلي: ${serverLabel(AuthApi.defaultBaseUrl)}',
            ),
            style: const TextStyle(fontSize: 12),
            textDirection: TextDirection.ltr,
          ),
        ],
      ),
      actions: [
        if (AuthApi.usesCustomServer)
          TextButton(
            onPressed: busy ? null : _useBuiltIn,
            child: Text(_t(context, 'Use built-in', 'العنوان الأصلي')),
          ),
        TextButton(
          onPressed: busy ? null : _test,
          child: Text(_t(context, 'Test', 'اختبار')),
        ),
        FilledButton(
          onPressed: busy ? null : _save,
          child: Text(_t(context, 'Save', 'حفظ')),
        ),
      ],
    );
  }
}
