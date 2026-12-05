// Mehrfachauswahl, Ordner-Filter, Teilen/Verschieben/Löschen und Ordnerverwaltung (Task_21).
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/storage/library.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:dictula/ui/home/home_screen.dart';
import 'package:dictula/ui/library/folders_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

Recording rec(int id, DateTime t) => Recording(
  recId: id,
  file: 'dictula_r${id.toString().padLeft(6, '0')}.opus',
  bootId: 1,
  rtcMs: 0,
  unixS: t.millisecondsSinceEpoch ~/ 1000,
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
  setUp(() {
    SharedPreferences.setMockInitialValues({});
    dir = Directory.systemTemp.createTempSync('dictula_libui_');
  });
  tearDown(() {
    try {
      dir.deleteSync(recursive: true);
    } catch (_) {}
  });

  Future<void> settle(WidgetTester t, [int n = 6]) async {
    for (var i = 0; i < n; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 50));
    }
  }

  // Datei-I/O ist auf langsamen Runnern (CI) nicht nach festen Runden fertig: bis zum Zielzustand warten.
  Future<void> settleUntil(WidgetTester t, bool Function() done, {int max = 200}) async {
    for (var i = 0; i < max && !done(); i++) {
      await settle(t, 1);
    }
  }

  final now = DateTime(2026, 12, 3, 12);

  Future<(SyncController, LibraryController, List<List<Recording>>)> pump(WidgetTester t) async {
    final store = RecordingStore(dir);
    final lib = LibraryController(LibraryStore(File('${dir.path}/library.json')));
    final shared = <List<Recording>>[];
    late SyncController s;
    await t.runAsync(() async {
      await store.save(rec(1, DateTime(2026, 12, 3, 8, 14)), Uint8List(4));
      await store.save(rec(2, DateTime(2026, 12, 3, 9, 30)), Uint8List(4));
      await store.save(rec(3, DateTime(2026, 12, 3, 10, 45)), Uint8List(4));
      await lib.init();
      await lib.saveFolder(const Folder(name: 'Ideen'));
      await lib.saveFolder(const Folder(name: 'Einkauf'));
      await lib.setTitle(2, 'Milch und Brot');
      s = SyncController(DeviceConnection(FakeCentral(), DeviceRegistry()), store);
      await s.init();
    });
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: HomeScreen(
          connection: s.connection,
          sync: s,
          library: lib,
          onPair: () {},
          onShare: shared.add,
          now: () => now,
        ),
      ),
    );
    await settle(t);
    return (s, lib, shared);
  }

  testWidgets('Titel statt Uhrzeit, Uhrzeit wandert in die Zeile darunter', (t) async {
    await pump(t);
    expect(find.text('Milch und Brot'), findsOneWidget);
    expect(find.textContaining('09:30'), findsOneWidget);
    expect(find.text('08:14'), findsOneWidget);
  });

  testWidgets('langes Drücken startet die Auswahl, Teilen übergibt alle markierten', (t) async {
    final (_, _, shared) = await pump(t);
    await t.longPress(find.text('08:14'));
    await settle(t);
    expect(find.text('1 ausgewählt'), findsOneWidget);
    await t.tap(find.text('10:45'));
    await settle(t);
    expect(find.text('2 ausgewählt'), findsOneWidget);
    await t.tap(find.byTooltip('Teilen'));
    await settle(t);
    expect(shared.single.map((r) => r.recId).toSet(), {1, 3});
    expect(find.text('2 ausgewählt'), findsNothing);
  });

  testWidgets('Auswahl abbrechen', (t) async {
    await pump(t);
    await t.longPress(find.text('08:14'));
    await settle(t);
    await t.tap(find.byTooltip('Auswahl beenden'));
    await settle(t);
    expect(find.text('1 ausgewählt'), findsNothing);
    expect(find.text('Aufnahmen'), findsWidgets);
  });

  testWidgets('In Ordner verschieben, danach nach Ordner filtern', (t) async {
    final (_, lib, _) = await pump(t);
    await t.longPress(find.text('08:14'));
    await t.tap(find.text('10:45'));
    await settle(t);
    await t.tap(find.byTooltip('In Ordner verschieben'));
    await settle(t);
    await t.tap(find.text('Ideen').last);
    await settle(t);
    expect(lib.folderOf(1), 'Ideen');
    expect(lib.folderOf(3), 'Ideen');
    expect(lib.folderOf(2), isNull);
    expect(find.text('2 ausgewählt'), findsNothing);

    await t.tap(find.widgetWithText(ChoiceChip, 'Ideen'));
    await settle(t);
    expect(find.text('08:14'), findsOneWidget);
    expect(find.text('Milch und Brot'), findsNothing);
    await t.tap(find.widgetWithText(ChoiceChip, 'Unsortiert'));
    await settle(t);
    expect(find.text('08:14'), findsNothing);
    expect(find.text('Milch und Brot'), findsOneWidget);
    await t.tap(find.widgetWithText(ChoiceChip, 'Alle'));
    await settle(t);
    expect(find.text('08:14'), findsOneWidget);
    expect(find.text('Milch und Brot'), findsOneWidget);
  });

  testWidgets('Löschen mehrerer Aufnahmen nach Bestätigung', (t) async {
    final (s, lib, _) = await pump(t);
    await t.longPress(find.text('Milch und Brot'));
    await t.tap(find.text('10:45'));
    await settle(t);
    await t.tap(find.byTooltip('Löschen'));
    await settle(t);
    expect(find.text('2 Aufnahmen löschen?'), findsOneWidget);
    await t.tap(find.widgetWithText(FilledButton, 'Löschen'));
    // Datei-I/O braucht unter Last mehr Runden
    for (var i = 0; i < 200 && (s.recordings.length > 1 || lib.titleOf(2) != null); i++) {
      await settle(t, 1);
    }
    await settle(t, 3);
    expect(s.recordings.map((r) => r.recId), [1]);
    expect(lib.titleOf(2), isNull);
    expect(find.text('Milch und Brot'), findsNothing);
    expect(find.text('08:14'), findsOneWidget);
  });

  testWidgets('Ordnerverwaltung: anlegen mit Beschreibung und KI-Anweisung, löschen', (t) async {
    final lib = LibraryController(LibraryStore(File('${dir.path}/library.json')));
    await t.runAsync(lib.init);
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: FoldersScreen(library: lib),
      ),
    );
    await settle(t);
    expect(find.text('Noch keine Ordner'), findsOneWidget);
    await t.tap(find.byTooltip('Ordner anlegen'));
    await settle(t);
    await t.enterText(find.widgetWithText(TextField, 'Name'), 'Blog');
    await t.enterText(
      find.widgetWithText(TextField, 'Wofür? (hilft beim automatischen Sortieren)'),
      'Ideen für Artikel',
    );
    await t.enterText(find.widgetWithText(TextField, 'Anweisung an Claude (optional)'), 'Als Blogpost ausformulieren');
    await t.tap(find.text('Speichern'));
    await settleUntil(t, () => find.byType(AlertDialog).evaluate().isEmpty && find.text('Blog').evaluate().isNotEmpty);
    expect(lib.folders.single.name, 'Blog');
    expect(lib.folders.single.instruction, 'Als Blogpost ausformulieren');
    expect(find.text('Blog'), findsOneWidget);
    expect(find.textContaining('Claude'), findsOneWidget);

    await t.tap(find.byTooltip('Ordner löschen'));
    await settle(t);
    await t.tap(find.widgetWithText(FilledButton, 'Löschen'));
    await settle(t);
    expect(lib.folders, isEmpty);
  });
}
