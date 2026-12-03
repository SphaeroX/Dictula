// Warteschlange: Reihenfolge, Fehler blockiert nicht, Wiederaufnahme nach Neustart, Bedingungen.
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/transcribe/transcription_queue.dart';
import 'package:flutter_test/flutter_test.dart';

class FakeEngine implements SpeechEngine {
  final List<int> seen = [];
  Set<int> failFor = {};
  @override
  String get modelName => 'fake-asr';
  @override
  Future<String> transcribe(Recording r, String path) async {
    seen.add(r.recId);
    if (failFor.contains(r.recId)) throw Exception('kaputt');
    return 'Text ${r.recId}';
  }
}

Recording rec(int id) => Recording(
  recId: id,
  file: 'dictula_r${id.toString().padLeft(6, '0')}.opus',
  bootId: 1,
  rtcMs: 0,
  unixS: 1796285640 + id * 100,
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
    dir = Directory.systemTemp.createTempSync('dictula_q_');
    store = RecordingStore(dir);
    for (final id in [3, 1, 2]) {
      await store.save(rec(id), Uint8List(4));
    }
  });
  tearDown(() => dir.deleteSync(recursive: true));

  test('alle offenen Aufnahmen nach recId, Markdown daneben', () async {
    final e = FakeEngine();
    final q = TranscriptionQueue(store, e);
    final n = await q.runOnce();
    expect(n, 3);
    expect(e.seen, [1, 2, 3]);
    final t = await q.transcriptOf(rec(2));
    expect(t!.text, 'Text 2');
    expect(File('${dir.path}/dictula_r000002.md').readAsStringSync(), contains('asr_seconds: '));
  });

  test('Fehler einer Datei blockiert nicht, Wiederholung höchstens 3-mal', () async {
    final e = FakeEngine()..failFor = {2};
    final q = TranscriptionQueue(store, e);
    await q.runOnce();
    expect(e.seen, [1, 2, 3]);
    expect(await q.transcriptOf(rec(3)), isNotNull);
    expect(await q.failedAttempts(2), 1);
    await q.runOnce();
    await q.runOnce();
    await q.runOnce();
    expect(e.seen.where((x) => x == 2).length, 3);
    expect(await q.pending(), isEmpty);
  });

  test('Neustart: schon Transkribiertes wird übersprungen', () async {
    final e1 = FakeEngine();
    await TranscriptionQueue(store, e1).runOnce(limit: 1);
    final e2 = FakeEngine();
    await TranscriptionQueue(store, e2).runOnce();
    expect(e1.seen, [1]);
    expect(e2.seen, [2, 3]);
  });

  test('Bedingung (z. B. Akku) verhindert den Lauf', () async {
    final e = FakeEngine();
    final q = TranscriptionQueue(store, e, mayRun: () async => false);
    expect(await q.runOnce(), 0);
    expect(e.seen, isEmpty);
  });

  test('Löschen der Aufnahme entfernt auch das Transkript', () async {
    final q = TranscriptionQueue(store, FakeEngine());
    await q.runOnce();
    await store.delete(rec(1));
    expect(File('${dir.path}/dictula_r000001.md').existsSync(), isFalse);
  });
}
