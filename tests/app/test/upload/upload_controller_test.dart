import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/upload/cloud_config.dart';
import 'package:dictula/upload/upload_controller.dart';
import 'package:dictula/upload/upload_queue.dart';
import 'package:flutter_test/flutter_test.dart';

class MemorySecrets implements SecretStore {
  final Map<String, String> data = {};
  @override
  Future<String?> read(String key) async => data[key];
  @override
  Future<void> write(String key, String value) async => data[key] = value;
  @override
  Future<void> delete(String key) async => data.remove(key);
}

class FakeBucket implements ObjectStore {
  final Map<String, Uint8List> objects = {};
  @override
  Future<void> put(String key, Uint8List body, String contentType) async => objects[key] = body;
}

Recording rec(int id) => Recording(
  recId: id,
  file: 'dictula_r${id.toString().padLeft(6, '0')}.opus',
  bootId: 1,
  rtcMs: 0,
  unixS: 1796285640,
  time: 'synced',
  codec: 'opus',
  frames: 50,
  durationS: 1,
  bytes: 4,
  crc32: 0,
  syncedAtMs: 0,
);

void main() {
  late Directory dir;
  late RecordingStore store;
  setUp(() async {
    dir = Directory.systemTemp.createTempSync('dictula_uc_');
    store = RecordingStore(dir);
    await store.save(rec(1), Uint8List(4));
    File('${dir.path}/dictula_r000001.md').writeAsStringSync('---\n---\n\nText');
  });
  tearDown(() => dir.deleteSync(recursive: true));

  test('Zugang wird im sicheren Speicher abgelegt und wieder gelesen', () async {
    final s = MemorySecrets();
    final c = CloudConfigStore(s);
    expect(await c.load(), isNull);
    await c.save(
      const R2Config(endpoint: 'https://a.r2.cloudflarestorage.com', bucket: 'b', accessKey: 'k', secretKey: 'geheim'),
    );
    final r = await c.load();
    expect(r!.secretKey, 'geheim');
    expect(s.data.values, contains('geheim')); // nur im SecretStore, nicht in Dateien
    expect(
      dir.listSync().where((f) => File(f.path).existsSync() && File(f.path).readAsStringSync().contains('geheim')),
      isEmpty,
    );
    await c.clear();
    expect(await c.load(), isNull);
  });

  test('ohne Zugang: kein Upload; mit Zugang: hochgeladen und Status gemerkt', () async {
    final secrets = MemorySecrets();
    final bucket = FakeBucket();
    final u = UploadController(store, CloudConfigStore(secrets), bucketFor: (_) => bucket);
    await u.init();
    expect(u.configured, isFalse);
    expect(await u.run(), 0);
    await u.saveConfig(const R2Config(endpoint: 'https://a', bucket: 'b', accessKey: 'k', secretKey: 's'));
    expect(u.configured, isTrue);
    expect(await u.run(), 1);
    expect(u.isUploaded(1), isTrue);
    expect(bucket.objects.keys.where((k) => k.endsWith('.md')), hasLength(1));
  });

  test('Erneut hochladen überschreibt dieselben Objekte', () async {
    final bucket = FakeBucket();
    final u = UploadController(store, CloudConfigStore(MemorySecrets()), bucketFor: (_) => bucket);
    await u.saveConfig(const R2Config(endpoint: 'https://a', bucket: 'b', accessKey: 'k', secretKey: 's'));
    await u.run();
    final keys = bucket.objects.keys.toSet();
    await u.reupload(rec(1));
    expect(bucket.objects.keys.toSet(), keys);
  });
}
