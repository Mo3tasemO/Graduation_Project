import 'package:flutter_test/flutter_test.dart';
import 'package:mindspeak_flutter/auth_api.dart';
import 'package:mindspeak_flutter/server_settings.dart';

void main() {
  test('a laptop address becomes the full backend URL', () {
    expect(
      AuthApi.normalizeServerAddress('10.26.166.68'),
      'http://10.26.166.68:8001/api/v1',
    );
    expect(
      AuthApi.normalizeServerAddress(' 192.168.1.3:8001 '),
      'http://192.168.1.3:8001/api/v1',
    );
    expect(
      AuthApi.normalizeServerAddress('http://192.168.1.3:8001/api/v1/'),
      'http://192.168.1.3:8001/api/v1',
    );
    expect(
      AuthApi.normalizeServerAddress('localhost'),
      'http://localhost:8001/api/v1',
    );
  });

  test('a hosted server name uses https', () {
    expect(
      AuthApi.normalizeServerAddress('mindspeak.onrender.com'),
      'https://mindspeak.onrender.com/api/v1',
    );
    expect(
      AuthApi.normalizeServerAddress('https://mindspeak.onrender.com'),
      'https://mindspeak.onrender.com/api/v1',
    );
  });

  test('things that are not addresses are refused', () {
    expect(AuthApi.normalizeServerAddress(''), isNull);
    expect(AuthApi.normalizeServerAddress('my laptop'), isNull);
    expect(AuthApi.normalizeServerAddress('ftp://10.0.0.1'), isNull);
  });

  test('the server is shown as host and port', () {
    expect(serverLabel('http://10.26.166.68:8001/api/v1'), '10.26.166.68:8001');
    expect(serverLabel('https://mindspeak.onrender.com/api/v1'), 'mindspeak.onrender.com');
  });

  test('choosing a server and going back to the built-in one', () {
    AuthApi.useServer('http://10.0.0.5:8001/api/v1');
    expect(AuthApi.baseUrl, 'http://10.0.0.5:8001/api/v1');
    expect(AuthApi.usesCustomServer, isTrue);
    AuthApi.useServer(null);
    expect(AuthApi.baseUrl, AuthApi.defaultBaseUrl);
    expect(AuthApi.usesCustomServer, isFalse);
  });
}
