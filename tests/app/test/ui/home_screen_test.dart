// Aufnahmeliste (docs/design.md, Screens 1–3): leer, mit Einträgen, Fortschritt, Fehler.
import 'dart:io';

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/transcribe/transcription_controller.dart';
import 'package:dictula/transcribe/transcription_queue.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:dictula/ui/format.dart';
import 'package:dictula/ui/home/home_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

class _NoEngine implements SpeechEngine {
  @override
  String get modelName => 'fake';
  @override
  Future<String> transcribe(Recording r, String path) async => '';
}

List<List<int>> packets(int n) => [
  for (var i = 0; i < n; i++) [0x78, for (var k = 0; k < 40; k++) (i + k) & 0xFF],
];

void main() {
  late Directory dir;
  setUp(() {
    SharedPreferences.setMockInitialValues({});
    dir = Directory.systemTemp.createTempSync('dictula_home_');
  });
  tearDown(() {
    try {
      dir.deleteSync(recursive: true);
    } catch (_) {}
  });

  Future<void> settle(WidgetTester t, [int n = 15]) async {
    for (var i = 0; i < n; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 50));
    }
  }

  Future<(FakeCentral, DeviceConnection, SyncController)> pump(
    WidgetTester t, {
    required DateTime now,
    void Function(FakeCentral)? setup,
  }) async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await t.runAsync(() => DeviceRegistry().save('AA:BB', 'Dictula-4892'));
    setup?.call(c);
    final conn = DeviceConnection(
      c,
      DeviceRegistry(),
      timeout: const Duration(milliseconds: 200),
      retryInterval: const Duration(seconds: 30),
    );
    final s = SyncController(conn, RecordingStore(dir));
    await t.runAsync(s.init);
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: HomeScreen(connection: conn, sync: s, onPair: () {}, now: () => now),
      ),
    );
    await t.runAsync(conn.start);
    await settle(t);
    return (c, conn, s);
  }

  testWidgets('leer: Leerzustand und Speicherzeile', (t) async {
    final (_, conn, s) = await pump(t, now: DateTime(2026, 12, 3, 9));
    expect(find.text('Noch keine Aufnahmen'), findsOneWidget);
    expect(find.textContaining('0 % belegt'), findsOneWidget);
    expect(find.textContaining('min frei'), findsOneWidget);
    s.dispose();
    conn.dispose();
  });

  testWidgets('nach dem Sync: Einträge nach Tag gruppiert, Snackbar', (t) async {
    final today = DateTime(2026, 12, 3, 8, 14);
    final yesterday = DateTime(2026, 12, 2, 18, 3);
    final (_, conn, s) = await pump(
      t,
      now: DateTime(2026, 12, 3, 9),
      setup: (c) => c.devices['AA:BB']!
        ..addRecording(packets(500), unixS: yesterday.millisecondsSinceEpoch ~/ 1000, timeFlags: 2)
        ..addRecording(packets(6700), unixS: today.millisecondsSinceEpoch ~/ 1000, timeFlags: 2)
        ..addRecording(packets(50)),
    );
    // auf das Ende des Syncs warten (unter Last dauert er länger als die festen Runden)
    for (var i = 0; i < 100 && s.lastResult == null; i++) {
      await settle(t, 1);
    }
    await settle(t, 3);
    expect(find.text('HEUTE'), findsOneWidget);
    expect(find.text('GESTERN'), findsOneWidget);
    expect(find.text('08:14'), findsOneWidget);
    expect(find.text('18:03'), findsOneWidget);
    expect(find.text('2:14'), findsOneWidget); // 6700 Frames à 20 ms
    expect(find.text('0:10'), findsOneWidget);
    expect(find.text('Synchronisiert'), findsNWidgets(3));
    expect(find.text('Zeit geschätzt'), findsOneWidget); // dritte ohne Gerätezeit
    expect(find.text('3 Aufnahmen synchronisiert'), findsOneWidget);
    s.dispose();
    conn.dispose();
  });

  testWidgets('Gerät nicht erreichbar: Banner und Synchronisieren-Knopf', (t) async {
    final (c, conn, s) = await pump(t, now: DateTime(2026, 12, 3, 9), setup: (c) => c.advertising = false);
    expect(find.text('Gerät nicht erreichbar'), findsOneWidget);
    expect(find.text('Nicht verbunden'), findsOneWidget);
    c.advertising = true;
    c.devices['AA:BB']!.addRecording(packets(20));
    await t.tap(find.text('Synchronisieren'));
    await settle(t, 60);
    expect(find.text('Gerät nicht erreichbar'), findsNothing);
    expect(find.text('Synchronisiert'), findsOneWidget);
    s.dispose();
    conn.dispose();
  });

  test('Formate: Dauer, Größe, Tag', () {
    expect(formatDuration(134), '2:14');
    expect(formatDuration(3725), '1:02:05');
    expect(formatSize(312 * 1024), '312 KB');
    expect(formatSize(1153434), '1,1 MB');
    final now = DateTime(2026, 12, 3, 9);
    expect(dayLabel(DateTime(2026, 12, 3, 1), now), 'HEUTE');
    expect(dayLabel(DateTime(2026, 12, 2, 23), now), 'GESTERN');
    expect(dayLabel(DateTime(2026, 11, 30, 21), now), 'MO., 30.11.');
  });

  testWidgets('Modell-Download fehlgeschlagen → Einstellungen nennen den Grund', (t) async {
    final conn = DeviceConnection(FakeCentral(), DeviceRegistry());
    final tr = TranscriptionController(RecordingStore(dir), _NoEngine(), modelReadyCheck: () async => false);
    await t.runAsync(() => tr.downloadModel((_) async => throw const SocketException('Failed host lookup')));
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: HomeScreen(connection: conn, transcription: tr, onPair: () {}, onDownloadModel: () {}),
      ),
    );
    await t.tap(find.byTooltip('Einstellungen'));
    await settle(t, 3);
    expect(find.textContaining('Laden fehlgeschlagen'), findsOneWidget);
    expect(find.textContaining('Keine Internetverbindung'), findsOneWidget);
  });
}
