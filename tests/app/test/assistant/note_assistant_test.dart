// KI-Assistent (Task_23): Schema mit Ordner-Enum, Prompt, Antwort prüfen, Lauf über die Aufnahmen.
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/assistant/note_assistant.dart';
import 'package:dictula/storage/library.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

Recording rec(int id) => Recording(
  recId: id,
  file: 'dictula_r${id.toString().padLeft(6, '0')}.opus',
  bootId: 1,
  rtcMs: 0,
  unixS: 1796285640 + id,
  time: 'synced',
  codec: 'opus',
  frames: 50,
  durationS: 1,
  bytes: 4,
  crc32: 0,
  syncedAtMs: 0,
);

class FakeAssistant implements TextAssistant {
  final calls = <String>[];
  Suggestion Function(String text, List<Folder> folders) answer = (t, f) =>
      Suggestion(title: 'Titel ${t.length}', folder: f.isEmpty ? null : f.first.name);
  bool fail = false;
  @override
  Future<Suggestion> suggest(String transcript, List<Folder> folders) async {
    calls.add(transcript);
    if (fail) throw StateError('Modell weg');
    return answer(transcript, folders);
  }

  @override
  Future<void> release() async {}
}

void main() {
  const folders = [
    Folder(name: 'Einkauf', description: 'Einkaufslisten, Besorgungen'),
    Folder(name: 'Arbeit', description: 'Beruf, Kollegen, Termine im Büro'),
  ];

  test('Schema: Titel als String, Ordner nur aus der Liste oder „Unsortiert“', () {
    final s = suggestionSchema(folders);
    expect(s['type'], 'object');
    expect(s['required'], ['title', 'folder']);
    expect((s['properties'] as Map)['folder'], {
      'type': 'string',
      'enum': ['Einkauf', 'Arbeit', unsortedLabel],
    });
    expect((s['properties'] as Map)['title'], containsPair('type', 'string'));
    // ohne Ordner: nur Titel
    final t = suggestionSchema(const []);
    expect(t['required'], ['title']);
    expect((t['properties'] as Map).containsKey('folder'), isFalse);
  });

  test('Prompt nennt Ordner mit Beschreibung und das Diktat als Daten', () {
    final p = suggestionPrompt('Milch kaufen und Brot', folders);
    expect(p, contains('Einkauf: Einkaufslisten, Besorgungen'));
    expect(p, contains('Arbeit: Beruf, Kollegen, Termine im Büro'));
    expect(p, contains(unsortedLabel));
    expect(p, contains('Milch kaufen und Brot'));
    expect(p, contains('<diktat>'));
  });

  test('Antwort prüfen: Ordner muss existieren, Titel höchstens 6 Wörter / 60 Zeichen', () {
    expect(parseSuggestion({'title': 'Einkauf am Samstag', 'folder': 'Einkauf'}, folders).folder, 'Einkauf');
    expect(parseSuggestion({'title': 'x', 'folder': unsortedLabel}, folders).folder, isNull);
    expect(parseSuggestion({'title': 'x', 'folder': 'Urlaub'}, folders).folder, isNull);
    expect(
      parseSuggestion({
        'title': ' "Ein sehr langer Titel mit vielen Wörtern hier" ',
        'folder': 'Arbeit',
      }, folders).title,
      'Ein sehr langer Titel mit vielen',
    );
    expect(parseSuggestion({'title': 'A' * 100}, folders).title!.length, 60);
    expect(parseSuggestion({'title': '   '}, folders).title, isNull);
    expect(parseSuggestion({}, folders).title, isNull);
  });

  group('AssistantRunner', () {
    late Directory dir;
    late RecordingStore store;
    late LibraryController lib;
    late FakeAssistant fake;

    setUp(() async {
      SharedPreferences.setMockInitialValues({});
      dir = Directory.systemTemp.createTempSync('dictula_assist_');
      store = RecordingStore(dir);
      lib = LibraryController(LibraryStore(File('${dir.path}/library.json')));
      await lib.init();
      for (final f in folders) {
        await lib.saveFolder(f);
      }
      fake = FakeAssistant();
    });
    tearDown(() => dir.deleteSync(recursive: true));

    Future<void> add(int id, {String? text}) async {
      await store.save(rec(id), Uint8List(4));
      if (text != null) {
        File('${dir.path}/${rec(id).baseName}.md').writeAsStringSync('---\nmodel: "x"\n---\n\n$text');
      }
    }

    AssistantRunner runner({bool title = true, bool sort = true}) => AssistantRunner(
      store,
      lib,
      fake,
      settings: AssistantSettings(autoTitle: title, autoSort: sort),
      ready: () async => true,
    );

    test('bearbeitet nur transkribierte, noch nicht vorgeschlagene Aufnahmen, einmal', () async {
      await add(1, text: 'Milch kaufen');
      await add(2); // noch kein Transkript
      await add(3, text: 'Meeting mit Anna');
      final r = runner();
      expect(await r.run(), 2);
      expect(fake.calls, ['Milch kaufen', 'Meeting mit Anna']);
      expect(lib.titleOf(1), 'Titel 12');
      expect(lib.folderOf(1), 'Einkauf');
      expect(await r.run(), 0);
      expect(fake.calls, hasLength(2));
      expect(r.isPending(rec(2)), isFalse); // ohne Transkript wartet der Upload nicht
      expect(r.isPending(rec(1)), isFalse);
    });

    test('Einstellungen: nur Titel bzw. nur Sortieren', () async {
      await add(1, text: 'Milch');
      await runner(sort: false).run();
      expect(lib.titleOf(1), isNotNull);
      expect(lib.folderOf(1), isNull);
      await add(2, text: 'Brot');
      await runner(title: false).run();
      expect(lib.titleOf(2), isNull);
      expect(lib.folderOf(2), 'Einkauf');
    });

    test('Foreground Service nur während eines Laufs mit Arbeit', () async {
      await add(1, text: 'Milch');
      final busy = <bool>[];
      final r = AssistantRunner(
        store,
        lib,
        fake,
        settings: AssistantSettings(),
        ready: () async => true,
        onBusy: (b) async => busy.add(b),
      );
      await r.run();
      expect(busy, [true, false]);
      await r.run();
      expect(busy, [true, false]);
    });

    test('beides aus → nichts zu tun, nichts wartet', () async {
      await add(1, text: 'Milch');
      final r = runner(title: false, sort: false);
      expect(await r.run(), 0);
      expect(fake.calls, isEmpty);
      expect(r.isPending(rec(1)), isFalse);
    });

    test('vor dem Lauf wartet der Upload auf transkribierte, unbearbeitete Aufnahmen', () async {
      await add(1, text: 'Milch');
      final r = runner();
      expect(r.isPending(rec(1)), isTrue);
      await r.run();
      expect(r.isPending(rec(1)), isFalse);
    });

    test('Fehler einer Aufnahme: nach 2 Versuchen gilt sie als erledigt (Upload nicht blockiert)', () async {
      await add(1, text: 'Milch');
      fake.fail = true;
      final r = runner();
      expect(await r.run(), 0);
      expect(r.isPending(rec(1)), isTrue);
      expect(await r.run(), 0);
      expect(r.isPending(rec(1)), isFalse);
      expect(lib.titleOf(1), isNull);
    });

    test('Modell nicht bereit → kein Lauf, Upload wartet nicht', () async {
      await add(1, text: 'Milch');
      final r = AssistantRunner(
        store,
        lib,
        fake,
        settings: AssistantSettings(autoTitle: true, autoSort: true),
        ready: () async => false,
      );
      expect(await r.run(), 0);
      expect(fake.calls, isEmpty);
      expect(r.isPending(rec(1)), isFalse);
    });

    test('Einstellungen bleiben gespeichert', () async {
      final s = await AssistantSettings.load();
      expect(s.autoTitle, isTrue);
      expect(s.autoSort, isTrue);
      await s.save(autoTitle: false, autoSort: true);
      final s2 = await AssistantSettings.load();
      expect(s2.autoTitle, isFalse);
      expect(s2.autoSort, isTrue);
    });
  });
}
