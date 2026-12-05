// Ordner und Titel der Aufnahmen (Task_21): Ablage in library.json, übersteht Neustart.
import 'dart:io';

import 'package:dictula/storage/library.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  late Directory dir;
  setUp(() => dir = Directory.systemTemp.createTempSync('dictula_lib_'));
  tearDown(() => dir.deleteSync(recursive: true));

  Future<LibraryController> open() async {
    final c = LibraryController(LibraryStore(File('${dir.path}/library.json')));
    await c.init();
    return c;
  }

  test('leer: keine Ordner, alles unsortiert', () async {
    final c = await open();
    expect(c.folders, isEmpty);
    expect(c.folderOf(1), isNull);
    expect(c.titleOf(1), isNull);
  });

  test('Ordner anlegen, Aufnahmen verschieben, übersteht Neustart', () async {
    final c = await open();
    await c.saveFolder(const Folder(name: 'Einkauf', description: 'Einkaufslisten'));
    await c.saveFolder(const Folder(name: 'Ideen', instruction: 'Als Blogpost ausformulieren'));
    await c.move([1, 2], 'Einkauf');
    await c.move([3], 'Ideen');
    final d = await open();
    expect(d.folders.map((f) => f.name), ['Einkauf', 'Ideen']);
    expect(d.folders.first.description, 'Einkaufslisten');
    expect(d.folders.last.instruction, 'Als Blogpost ausformulieren');
    expect(d.folderOf(1), 'Einkauf');
    expect(d.folderOf(2), 'Einkauf');
    expect(d.folderOf(3), 'Ideen');
    expect(d.inFolder([1, 2, 3, 4], 'Einkauf'), [1, 2]);
    expect(d.inFolder([1, 2, 3, 4], null), [4]);
  });

  test('Ordner umbenennen nimmt die Aufnahmen mit; löschen → unsortiert', () async {
    final c = await open();
    await c.saveFolder(const Folder(name: 'Arbeit'));
    await c.move([5], 'Arbeit');
    await c.saveFolder(
      const Folder(name: 'Job', description: 'Beruf'),
      previousName: 'Arbeit',
    );
    expect(c.folders.single.name, 'Job');
    expect(c.folderOf(5), 'Job');
    await c.deleteFolder('Job');
    expect(c.folders, isEmpty);
    expect(c.folderOf(5), isNull);
  });

  test('doppelter oder leerer Ordnername wird abgelehnt', () async {
    final c = await open();
    await c.saveFolder(const Folder(name: 'Ideen'));
    expect(() => c.saveFolder(const Folder(name: ' ideen ')), throwsArgumentError);
    expect(() => c.saveFolder(const Folder(name: '  ')), throwsArgumentError);
  });

  test('verschieben nach null → unsortiert', () async {
    final c = await open();
    await c.saveFolder(const Folder(name: 'A'));
    await c.move([1], 'A');
    await c.move([1], null);
    expect(c.folderOf(1), isNull);
  });

  test('automatischer Vorschlag überschreibt keine manuelle Wahl', () async {
    final c = await open();
    await c.saveFolder(const Folder(name: 'A'));
    await c.saveFolder(const Folder(name: 'B'));
    await c.applySuggestion(1, title: 'Milch kaufen', folder: 'A');
    expect(c.titleOf(1), 'Milch kaufen');
    expect(c.folderOf(1), 'A');
    expect(c.wasSuggested(1), isTrue);
    await c.setTitle(1, 'Eigener Titel');
    await c.move([1], 'B');
    await c.applySuggestion(1, title: 'Anderer Titel', folder: 'A');
    expect(c.titleOf(1), 'Eigener Titel');
    expect(c.folderOf(1), 'B');
  });

  test('Vorschlag mit unbekanntem Ordner → Titel ja, Ordner bleibt unsortiert', () async {
    final c = await open();
    await c.applySuggestion(2, title: 'Notiz', folder: 'Gibt es nicht');
    expect(c.titleOf(2), 'Notiz');
    expect(c.folderOf(2), isNull);
  });

  test('vergessen entfernt Titel und Ordner gelöschter Aufnahmen', () async {
    final c = await open();
    await c.saveFolder(const Folder(name: 'A'));
    await c.move([1], 'A');
    await c.setTitle(1, 'X');
    await c.forget([1]);
    final d = await open();
    expect(d.folderOf(1), isNull);
    expect(d.titleOf(1), isNull);
  });

  test('Frontmatter-Felder für den Upload: Titel, Ordner, Anweisung', () async {
    final c = await open();
    await c.saveFolder(const Folder(name: 'Ideen', instruction: 'Als Blogpost "ausformulieren"'));
    await c.move([1], 'Ideen');
    await c.setTitle(1, 'Neue App');
    expect(c.frontmatterOf(1), {
      'title': 'Neue App',
      'folder': 'Ideen',
      'ai_instruction': 'Als Blogpost "ausformulieren"',
    });
    expect(c.frontmatterOf(2), isEmpty);
  });

  test('kaputte Datei → leere Bibliothek statt Absturz', () async {
    File('${dir.path}/library.json').writeAsStringSync('{kaputt');
    final c = await open();
    expect(c.folders, isEmpty);
  });
}
