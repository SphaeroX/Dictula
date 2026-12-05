// Upload nach R2: Schlüssel, Idempotenz, Wiederholung, Status (Task_18).
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/upload/upload_queue.dart';
import 'package:flutter_test/flutter_test.dart';

class FakeBucket implements ObjectStore {
  final Map<String, Uint8List> objects = {};
  final List<String> puts = [];
  int failNext = 0;
  @override
  Future<void> put(String key, Uint8List body, String contentType) async {
    puts.add(key);
    if (failNext > 0) {
      failNext--;
      throw const SocketException('Netz weg');
    }
    objects[key] = body;
  }
}

Recording rec(int id, {int? unixS = 1796285640, String time = 'synced'}) => Recording(
  recId: id,
  file: 'dictula_r${id.toString().padLeft(6, '0')}.opus',
  bootId: 1,
  rtcMs: 0,
  unixS: unixS,
  time: time,
  codec: 'opus',
  frames: 50,
  durationS: 1,
  bytes: 4,
  crc32: 0,
  syncedAtMs: 1796290000000,
);

void main() {
  late Directory dir;
  late RecordingStore store;
  setUp(() async {
    dir = Directory.systemTemp.createTempSync('dictula_up_');
    store = RecordingStore(dir);
  });
  tearDown(() => dir.deleteSync(recursive: true));

  Future<void> addWithTranscript(Recording r) async {
    await store.save(r, Uint8List.fromList([1, 2, 3, 4]));
    File('${dir.path}/${r.baseName}.md').writeAsStringSync('---\nid: "x"\n---\n\nText');
  }

  test('Schlüssel: UTC, Monat als Ordner, recId, Kennzeichen für geschätzte Zeit', () {
    // 1796285640 = 2026-12-03 08:14:00 UTC
    expect(
      objectBaseKey(rec(7), DateTime.utc(2026, 12, 3, 8, 14), estimated: false),
      'inbox/2026/12/2026-12-03_081400Z_r000007',
    );
    expect(
      objectBaseKey(rec(7), DateTime.utc(2026, 1, 9, 23, 5, 7), estimated: true),
      'inbox/2026/01/2026-01-09_230507Z_r000007_zeit-geschaetzt',
    );
  });

  test('lädt .md und Audio hoch, nur Aufnahmen mit Transkript', () async {
    await addWithTranscript(rec(1));
    await store.save(rec(2), Uint8List(4)); // ohne Transkript
    final b = FakeBucket();
    final q = UploadQueue(store, b);
    expect(await q.runOnce(), 1);
    expect(b.objects.keys, {
      'inbox/2026/12/2026-12-03_081400Z_r000001.md',
      'inbox/2026/12/2026-12-03_081400Z_r000001.opus',
    });
    expect(await q.isUploaded(rec(1)), isTrue);
    expect(await q.isUploaded(rec(2)), isFalse);
  });

  test('kein Doppel-Upload: zweiter Lauf lädt nichts, Schlüssel bleibt auch bei neuer Zeitschätzung', () async {
    await addWithTranscript(rec(1, unixS: null, time: 'unknown'));
    final b = FakeBucket();
    final q1 = UploadQueue(store, b, now: () => DateTime.utc(2026, 12, 3, 9));
    await q1.runOnce();
    final keys = b.objects.keys.toSet();
    expect(keys.first, contains('_zeit-geschaetzt'));
    b.puts.clear();
    await UploadQueue(store, b, now: () => DateTime.utc(2026, 12, 4, 9)).runOnce();
    expect(b.puts, isEmpty);
    await q1.reupload(rec(1, unixS: null, time: 'unknown'));
    expect(b.objects.keys.toSet(), keys); // gleiche Schlüssel überschrieben, keine neuen
  });

  test('Netzfehler: Aufnahme bleibt offen, nächster Lauf holt nach, die anderen laufen weiter', () async {
    await addWithTranscript(rec(1));
    await addWithTranscript(rec(2));
    final b = FakeBucket()..failNext = 1;
    final q = UploadQueue(store, b);
    expect(await q.runOnce(), 1);
    expect(await q.isUploaded(rec(1)), isFalse);
    expect(await q.isUploaded(rec(2)), isTrue);
    expect(await q.runOnce(), 1);
    expect(await q.isUploaded(rec(1)), isTrue);
  });

  test('Löschen der Aufnahme entfernt den Upload-Vermerk', () async {
    await addWithTranscript(rec(1));
    await UploadQueue(store, FakeBucket()).runOnce();
    await store.delete(rec(1));
    expect(File('${dir.path}/dictula_r000001.upload.json').existsSync(), isFalse);
  });

  test('Titel, Ordner und KI-Anweisung landen im Frontmatter des hochgeladenen Transkripts', () async {
    await addWithTranscript(rec(9));
    final b = FakeBucket();
    final q = UploadQueue(
      store,
      b,
      extraFields: (r) => {'title': 'Neue "App"', 'folder': 'Ideen', 'ai_instruction': 'Als Blogpost'},
    );
    await q.runOnce();
    final md = String.fromCharCodes(b.objects.entries.firstWhere((e) => e.key.endsWith('.md')).value);
    expect(
      md,
      startsWith('---\nid: "x"\ntitle: "Neue \\"App\\""\nfolder: "Ideen"\nai_instruction: "Als Blogpost"\n---\n'),
    );
    expect(md, endsWith('Text'));
    // lokale Datei bleibt unverändert
    expect(File('${dir.path}/${rec(9).baseName}.md').readAsStringSync(), '---\nid: "x"\n---\n\nText');
  });

  test('erneut senden (Ordner mit KI-Anweisung) legt ein neues Inbox-Objekt an', () async {
    await addWithTranscript(rec(7));
    final b = FakeBucket();
    final q = UploadQueue(store, b, now: () => DateTime.utc(2026, 12, 3, 9), extraFields: (_) => {'folder': 'Blog'});
    await q.runOnce();
    final first = b.objects.keys.where((k) => k.endsWith('.md')).single;
    await q.resend(rec(7));
    final mds = b.objects.keys.where((k) => k.endsWith('.md')).toList();
    expect(mds, hasLength(2));
    final second = mds.firstWhere((k) => k != first);
    expect(second, startsWith(first.substring(0, first.length - 3)));
    expect(second, endsWith('_2.md'));
    expect(String.fromCharCodes(b.objects[second]!), contains('folder: "Blog"'));
    await q.resend(rec(7));
    expect(b.objects.keys.where((k) => k.endsWith('_3.md')), hasLength(1));
    expect(await q.isUploaded(rec(7)), isTrue);
  });

  test('zurückgehaltene Aufnahmen (KI-Assistent noch offen) werden erst später hochgeladen', () async {
    await addWithTranscript(rec(1));
    await addWithTranscript(rec(2));
    var hold = {1};
    final b = FakeBucket();
    final q = UploadQueue(store, b, holdBack: (r) => hold.contains(r.recId));
    expect(await q.runOnce(), 1);
    expect(b.objects.keys.where((k) => k.contains('r000001')), isEmpty);
    hold = {};
    expect(await q.runOnce(), 1);
    expect(b.objects.keys.where((k) => k.contains('r000001')), isNotEmpty);
  });
}
