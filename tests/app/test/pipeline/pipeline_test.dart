// Task_24: Kette Sync → Spracherkennung → Assistent → Upload als eigene Klasse (vorher im Widget).
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/pipeline/pipeline.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:dictula/transcribe/transcription_controller.dart';
import 'package:dictula/transcribe/transcription_queue.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

class LogEngine implements SpeechEngine {
  LogEngine(this.log);
  final List<String> log;
  @override
  String get modelName => 'fake';
  @override
  Future<String> transcribe(Recording r, String path) async {
    log.add('tr${r.recId}');
    return 'Hallo';
  }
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
  bytes: 10,
  crc32: 0,
  syncedAtMs: 0,
);

List<List<int>> packets(int n) => [
  for (var i = 0; i < n; i++) [0x78, for (var k = 0; k < 40; k++) (i + k) & 0xFF],
];

void main() {
  late Directory dir;
  late RecordingStore store;
  late List<String> log;
  setUp(() {
    SharedPreferences.setMockInitialValues({});
    dir = Directory.systemTemp.createTempSync('dictula_pipe_');
    store = RecordingStore(dir);
    log = [];
  });
  tearDown(() => dir.deleteSync(recursive: true));

  TranscriptionController tc() => TranscriptionController(store, LogEngine(log), modelReadyCheck: () async => true);

  Future<void> until(bool Function() cond) async {
    for (var i = 0; i < 200 && !cond(); i++) {
      await Future<void>.delayed(const Duration(milliseconds: 10));
    }
  }

  test('abgeschlossener Sync startet die Spracherkennung', () async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    c.devices['AA:BB']!.addRecording(packets(20));
    final conn = DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 150));
    final sync = SyncController(conn, store);
    final tr = tc();
    final p = Pipeline(sync: sync, transcription: tr, upload: () async => log.add('up'));
    p.attach();
    await sync.init();
    await tr.init();
    await conn.start();
    await until(() => log.contains('up'));
    expect(log.first, startsWith('tr'));
    expect(log.last, 'up');
    p.detach();
    conn.dispose();
  });

  test('mit Assistent: erst wenn die Warteschlange leer ist, Assistent, dann Upload', () async {
    await store.save(rec(1), Uint8List(4));
    await store.save(rec(2), Uint8List(4));
    final tr = tc();
    final p = Pipeline(transcription: tr, assist: () async => log.add('ki'), upload: () async => log.add('up'));
    p.attach();
    await tr.init();
    await tr.run();
    await until(() => log.contains('up'));
    expect(log, ['tr1', 'tr2', 'ki', 'up']);
    p.detach();
  });

  test('ohne Assistent: Upload nach jeder Erkennung', () async {
    await store.save(rec(1), Uint8List(4));
    await store.save(rec(2), Uint8List(4));
    final tr = tc();
    final p = Pipeline(transcription: tr, upload: () async => log.add('up'));
    p.attach();
    await tr.init();
    await tr.run();
    await until(() => log.where((e) => e == 'up').length == 2);
    // Upload wird je Erkennung angestoßen (nicht abgewartet, wie bisher im Widget)
    expect(log.where((e) => e == 'up'), hasLength(2));
    expect(log.where((e) => e.startsWith('tr')), ['tr1', 'tr2']);
    p.detach();
  });

  test('Start: Upload-Stand laden, Erkennung, Assistent, Upload', () async {
    await store.save(rec(1), Uint8List(4));
    final p = Pipeline(
      transcription: tc(),
      assist: () async => log.add('ki'),
      upload: () async => log.add('up'),
      uploadInit: () async => log.add('init'),
    );
    await p.start();
    expect(log, ['init', 'tr1', 'ki', 'up']);
  });

  test('runAfterSync kehrt erst zurück, wenn Erkennung, Assistent und Upload fertig sind', () async {
    await store.save(rec(1), Uint8List(4));
    final tr = tc();
    await tr.init();
    final p = Pipeline(transcription: tr, assist: () async => log.add('ki'), upload: () async => log.add('up'));
    await p.runAfterSync();
    expect(log, ['tr1', 'ki', 'up']);
  });
}
