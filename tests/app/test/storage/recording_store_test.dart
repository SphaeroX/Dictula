import 'dart:io';

import 'package:dictula/storage/recording_store.dart';
import 'package:flutter_test/flutter_test.dart';

Recording rec(int id, {int? unixS, String time = 'synced', double dur = 10}) => Recording(
  recId: id,
  file: 'dictula_r${id.toString().padLeft(6, '0')}.opus',
  bootId: 3,
  rtcMs: 1000 * id,
  unixS: unixS,
  time: time,
  codec: 'opus',
  frames: (dur * 50).round(),
  durationS: dur,
  bytes: 100,
  crc32: 1,
  syncedAtMs: 0,
);

void main() {
  late Directory dir;
  setUp(() => dir = Directory.systemTemp.createTempSync('dictula_store_'));
  tearDown(() => dir.deleteSync(recursive: true));

  test('speichern, laden (nach recId), löschen', () async {
    final s = RecordingStore(dir);
    final b = rec(2, unixS: 200);
    await s.save(b, [1, 2, 3]);
    await s.save(rec(1, unixS: 100), [4]);
    final all = await s.list();
    expect(all.map((r) => r.recId), [1, 2]);
    expect(File('${dir.path}/${b.file}').readAsBytesSync(), [1, 2, 3]);
    await s.delete(all.last);
    expect((await s.list()).map((r) => r.recId), [1]);
    expect(File('${dir.path}/${b.file}').existsSync(), isFalse);
  });

  test('JSON enthält die Felder des CLI', () async {
    final s = RecordingStore(dir);
    await s.save(rec(7, unixS: 1796284800), [0]);
    final json = File('${dir.path}/dictula_r000007.json').readAsStringSync();
    for (final k in [
      'rec_id', 'file', 'boot_id', 'rtc_ms', 'unix_s', 'date_utc', 'time', 'codec', //
      'frames', 'duration_s', 'bytes', 'crc32',
    ]) {
      expect(json, contains('"$k"'));
    }
    expect(json, contains('"date_utc": "2026-12-03T08:00:00+00:00"'));
  });

  test('Metadaten ohne Mediendatei gelten als nicht vorhanden', () async {
    final s = RecordingStore(dir);
    final r = rec(3);
    await s.save(r, [1]);
    File('${dir.path}/${r.file}').deleteSync();
    expect(await s.list(), isEmpty);
  });

  test('Zeit schätzen: unbekannte Aufnahmen vor der nächsten bekannten', () {
    final list = [
      rec(1, time: 'unknown', dur: 60),
      rec(2, time: 'unknown', dur: 30),
      rec(3, unixS: 10000),
      rec(4, time: 'unknown'),
    ];
    final t = estimateStartTimes(list, nowS: 50000);
    expect(t[3], (s: 10000, estimated: false));
    // rec 2 endet spätestens beim Start von rec 3, rec 1 vor rec 2
    expect(t[2], (s: 10000 - 30, estimated: true));
    expect(t[1], (s: 10000 - 30 - 60, estimated: true));
    // nach der letzten bekannten: Sync-Zeitpunkt minus Dauer
    expect(t[4], (s: 50000 - 10, estimated: true));
  });
}
