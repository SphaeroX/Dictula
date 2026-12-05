// Sync-Engine: LIST → READ (fortsetzbar) → Datei + CRC → COMMIT (docs/protocol.md, Ablauf).
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/ble/device_client.dart';
import 'package:dictula/export/frame_stream.dart';
import 'package:dictula/export/ogg_opus.dart';
import 'package:dictula/protocol/crc32.dart';
import 'package:dictula/protocol/messages.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/sync/sync_engine.dart';
import 'package:flutter_test/flutter_test.dart';

import '../support/fake_device.dart';

List<List<int>> packets(int n, int seed) => [
  for (var i = 0; i < n; i++) [0x78, for (var k = 0; k < 30 + (i * 7 + seed) % 60; k++) (i * 13 + k + seed) & 0xFF],
];

void main() {
  late Directory dir;
  late RecordingStore store;
  const fast = Duration(milliseconds: 150);

  setUp(() {
    dir = Directory.systemTemp.createTempSync('dictula_sync_');
    store = RecordingStore(dir);
  });
  tearDown(() => dir.deleteSync(recursive: true));

  SyncEngine engine(FakeDevice d) => SyncEngine(DeviceClient(d, timeout: fast), store, chunk: 512, window: 4);

  test('Normalfall: alle Aufnahmen als Ogg Opus + JSON, danach COMMIT', () async {
    final d = FakeDevice();
    final a = d.addRecording(packets(120, 1), unixS: 1796284800, timeFlags: 2);
    final b = d.addRecording(packets(40, 2));
    final progress = <SyncProgress>[];
    final r = await engine(d).run(onProgress: progress.add);
    expect(r.pulled, 2);
    expect(r.committed, 2);
    expect(r.bytesRead, a.data.length + b.data.length);
    expect(d.recordings.every((x) => x.synced), isTrue);

    final recs = await store.list();
    expect(recs.map((x) => x.recId), [1, 2]);
    final first = recs.first;
    expect(first.file, 'dictula_r000001.opus');
    expect(first.unixS, 1796284800);
    expect(first.time, 'synced');
    expect(first.crc32, crc32(a.data));
    expect(first.durationS, 2.4);
    final expected = buildOggOpus(
      splitFrameStream(a.data),
      preskip: 312,
      serial: 1,
      tags: [('DICTULA_REC_ID', '1'), ('DICTULA_BOOT_ID', '3'), ('DATE', '2026-12-03T08:00:00+00:00')],
    );
    expect(File('${dir.path}/${first.file}').readAsBytesSync(), expected);
    expect(recs[1].time, 'unknown');
    expect(dir.listSync().where((f) => f.path.endsWith('.part')), isEmpty);
    expect(progress.last.bytesDone, progress.last.bytesTotal);
  });

  test('COMMIT erst nach dem Speichern der Datei', () async {
    final d = FakeDevice();
    d.addRecording(packets(10, 3));
    var fileExistedAtCommit = false;
    final e = engine(d);
    e.beforeCommit = (rec) => fileExistedAtCommit = File('${dir.path}/${rec.file}').existsSync();
    await e.run();
    expect(fileExistedAtCommit, isTrue);
  });

  test('Abbruch mitten in READ → Fortsetzen ab .part, Datei identisch', () async {
    final d = FakeDevice()..dropAfterReads = 3;
    final a = d.addRecording(packets(200, 4));
    await expectLater(engine(d).run(), throwsA(isA<ProtocolException>()));
    final part = File('${dir.path}/dictula_r000001.part');
    expect(part.existsSync(), isTrue);
    final have = part.lengthSync();
    expect(have, greaterThan(0));
    expect(have, lessThan(a.data.length));
    expect(d.recordings.single.synced, isFalse);

    final d2 = d.reconnect();
    final r = await engine(d2).run();
    expect(r.pulled, 1);
    expect(d2.readOffsets.first, have);
    final rec = (await store.list()).single;
    expect(rec.crc32, crc32(a.data));
    expect(part.existsSync(), isFalse);
    expect(d2.recordings.single.synced, isTrue);
  });

  test('CRC-Fehler beim COMMIT → lokale Kopie verworfen, Aufnahme bleibt auf dem Gerät', () async {
    final d = FakeDevice()..corruptCommit = true;
    d.addRecording(packets(10, 5));
    final r = await engine(d).run();
    expect(r.failed, 1);
    expect(r.committed, 0);
    expect(await store.list(), isEmpty);
    expect(d.recordings.single.synced, isFalse);
  });

  test('bereits gespeicherte Aufnahme wird nicht erneut gelesen, nur bestätigt', () async {
    final d = FakeDevice();
    d.addRecording(packets(10, 6));
    final e = engine(d);
    e.beforeCommit = (_) => throw StateError('App abgestürzt vor COMMIT');
    await expectLater(e.run(), throwsStateError);
    expect((await store.list()), hasLength(1));
    final d2 = d.reconnect();
    final r = await engine(d2).run();
    expect(r.pulled, 0);
    expect(r.skipped, 1);
    expect(r.committed, 1);
    expect(d2.readOffsets, isEmpty);
    expect(d2.recordings.single.synced, isTrue);
  });

  test('ADPCM-Aufnahme wird als WAV gespeichert', () async {
    final d = FakeDevice();
    final frame = Uint8List(164);
    d.addRecording([frame, frame], codec: 1);
    await engine(d).run();
    final rec = (await store.list()).single;
    expect(rec.file, endsWith('.wav'));
    expect(rec.codec, 'ima-adpcm');
    expect(File('${dir.path}/${rec.file}').lengthSync(), 44 + 2 * 320 * 2);
  });

  test('LIST blättert über mehr als eine Seite', () async {
    final d = FakeDevice();
    for (var i = 0; i < 5; i++) {
      d.addRecording(packets(2, i));
    }
    final c = DeviceClient(d, timeout: fast);
    final all = await c.listAll(pageSize: 2);
    expect(all.map((e) => e.recId), [1, 2, 3, 4, 5]);
    expect(d.commands.where((x) => x == cmdList).length, 4); // 2 + 2 + 1 + leere Seite
  });

  test('Notiz aus Segmenten → eine Datei, jedes Segment bestätigt (Task_26)', () async {
    final d = FakeDevice();
    final a = d.addRecording(packets(50, 1), unixS: 1796284800, timeFlags: 2);
    final b = d.addRecording(packets(20, 2))..noteOff = 1;
    d.addRecording(packets(5, 3)).synced = true; // verworfen, Lücke in der rec_id
    final c = d.addRecording(packets(30, 4))..noteOff = 3;
    final solo = d.addRecording(packets(10, 5));
    final r = await engine(d).run();
    expect(r.pulled, 2);
    expect(r.committed, 4);
    expect([a, b, c, solo].every((x) => x.synced), isTrue);
    final recs = await store.list();
    expect(recs.map((x) => x.recId), [1, 5]);
    final note = recs.first;
    final joined = Uint8List.fromList([...a.data, ...b.data, ...c.data]);
    expect(note.file, 'dictula_r000001.opus');
    expect(note.frames, 100);
    expect(note.durationS, 2.0);
    expect(note.bytes, joined.length);
    expect(note.crc32, crc32(joined));
    expect(note.segments.map((s) => s.recId), [1, 2, 4]);
    expect(note.segments[1].crc32, crc32(b.data));
    expect(splitFrameStream(joined).length, 100);
    expect(recs[1].segments.map((s) => s.recId), [5]);
  });

  test('Notiz: nur Teil bestätigt → Rest bestätigen, nichts neu lesen (Task_26)', () async {
    final d = FakeDevice();
    d.addRecording(packets(30, 1));
    final b = d.addRecording(packets(20, 2))..noteOff = 1;
    await engine(d).run();
    b.synced = false; // COMMIT für Segment 2 ging verloren
    d.readOffsets.clear();
    final r = await engine(d).run();
    expect(d.readOffsets, isEmpty);
    expect(r.committed, 1);
    expect(b.synced, isTrue);
    expect((await store.list()).single.segments.length, 2);
  });

  group('Task_26: manueller Sync schließt die offene Notiz ab', () {
    test('closeNote: NOTE_CLOSE vor LIST, offene Segmente werden mitgeholt', () async {
      final d = FakeDevice();
      d.addRecording(packets(20, 1));
      d.addRecording(packets(20, 2)).open = true;
      final r = await engine(d).run(closeNote: true);
      expect(d.noteCloseCalls, 1);
      expect(r.pulled, 2);
    });

    test('ohne closeNote bleibt die Notiz offen und unsichtbar', () async {
      final d = FakeDevice();
      d.addRecording(packets(20, 1));
      d.addRecording(packets(20, 2)).open = true;
      final r = await engine(d).run();
      expect(d.noteCloseCalls, 0);
      expect(r.pulled, 1);
    });

    test('ältere Firmware ohne NOTE_CLOSE: Sync läuft trotzdem', () async {
      final d = FakeDevice()..supportsNoteClose = false;
      d.addRecording(packets(20, 1));
      final r = await engine(d).run(closeNote: true);
      expect(r.pulled, 1);
    });
  });
}
