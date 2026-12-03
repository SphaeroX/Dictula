import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/transcribe/transcription_controller.dart';
import 'package:dictula/transcribe/transcription_queue.dart';
import 'package:flutter_test/flutter_test.dart';

class FakeEngine implements SpeechEngine {
  @override
  String get modelName => 'fake';
  @override
  Future<String> transcribe(Recording r, String path) async => 'Hallo ${r.recId}';
}

class Guard {
  final calls = <String>[];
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

void main() {
  late Directory dir;
  late RecordingStore store;
  setUp(() async {
    dir = Directory.systemTemp.createTempSync('dictula_tc_');
    store = RecordingStore(dir);
    await store.save(rec(1), Uint8List(4));
    await store.save(rec(2), Uint8List(4));
  });
  tearDown(() => dir.deleteSync(recursive: true));

  test('ohne Modell: nichts läuft, Zustand „Modell fehlt“', () async {
    final c = TranscriptionController(store, FakeEngine(), modelReadyCheck: () async => false);
    await c.init();
    expect(c.modelReady, isFalse);
    expect(await c.run(), 0);
    expect(c.isTranscribed(1), isFalse);
  });

  test('mit Modell: läuft, merkt sich transkribierte IDs, Text lesbar', () async {
    final starts = <String>[];
    final c = TranscriptionController(
      store,
      FakeEngine(),
      modelReadyCheck: () async => true,
      onBusy: (busy) async => starts.add(busy ? 'start' : 'stop'),
    );
    await c.init();
    expect(await c.run(), 2);
    expect(c.isTranscribed(1), isTrue);
    expect(c.isTranscribed(2), isTrue);
    expect(c.current, isNull);
    expect((await c.textOf(rec(2)))!.text, 'Hallo 2');
    expect(starts, ['start', 'stop']);
  });

  test('zweiter Aufruf während des Laufs startet keinen zweiten', () async {
    final c = TranscriptionController(store, FakeEngine(), modelReadyCheck: () async => true);
    await c.init();
    final a = c.run();
    final b = c.run();
    expect(await a + await b, 2);
  });
}
