/// R2-Zugang, abgelegt nur im sicheren Speicher des Handys (Android Keystore über
/// flutter_secure_storage), nie in Dateien oder Einstellungen im Klartext.
library;

import 'package:flutter_secure_storage/flutter_secure_storage.dart';

import 'upload_queue.dart';

abstract interface class SecretStore {
  Future<String?> read(String key);
  Future<void> write(String key, String value);
  Future<void> delete(String key);
}

class KeystoreSecretStore implements SecretStore {
  const KeystoreSecretStore();
  static const _s = FlutterSecureStorage();
  @override
  Future<String?> read(String key) => _s.read(key: key);
  @override
  Future<void> write(String key, String value) => _s.write(key: key, value: value);
  @override
  Future<void> delete(String key) => _s.delete(key: key);
}

class CloudConfigStore {
  CloudConfigStore(this.secrets);
  final SecretStore secrets;
  static const _keys = ['r2.endpoint', 'r2.bucket', 'r2.access_key', 'r2.secret_key'];

  Future<R2Config?> load() async {
    final v = [for (final k in _keys) await secrets.read(k) ?? ''];
    final c = R2Config(endpoint: v[0], bucket: v[1], accessKey: v[2], secretKey: v[3]);
    return c.complete ? c : null;
  }

  Future<void> save(R2Config c) async {
    final v = [c.endpoint, c.bucket, c.accessKey, c.secretKey];
    for (var i = 0; i < _keys.length; i++) {
      await secrets.write(_keys[i], v[i].trim());
    }
  }

  Future<void> clear() async {
    for (final k in _keys) {
      await secrets.delete(k);
    }
  }
}
