// Liste → Detail → Teilen/Löschen → zurück zur Liste (App-Gerüst).
import 'dart:io';

import 'package:dictula/app.dart';
import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_audio.dart';
import '../support/fake_central.dart';

void main() {
  late Directory dir;
  setUp(() {
    SharedPreferences.setMockInitialValues({});
    dir = Directory.systemTemp.createTempSync('dictula_flow_');
  });
  tearDown(() {
    try {
      dir.deleteSync(recursive: true);
    } catch (_) {}
  });

  Future<void> settle(WidgetTester t, [int n = 20]) async {
    for (var i = 0; i < n; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 100));
    }
  }

  // Sync und Datei-I/O sind auf langsamen Runnern (CI) nicht nach festen Runden fertig: erst die festen
  // Runden (Animationen), dann bis zum Zielzustand weiter warten.
  Future<void> settleUntil(WidgetTester t, int n, bool Function() done, {int max = 300}) async {
    await settle(t, n);
    for (var i = 0; i < max && !done(); i++) {
      await settle(t, 1);
    }
  }

  testWidgets('Eintrag antippen → Detail spielt Datei, Teilen, Löschen → zurück', (t) async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await t.runAsync(() => DeviceRegistry().save('AA:BB', 'Dictula-4892'));
    c.devices['AA:BB']!.addRecording(
      [
        for (var i = 0; i < 50; i++) [0x78, 1, 2, 3],
      ],
      unixS: DateTime.now().millisecondsSinceEpoch ~/ 1000 - 60,
      timeFlags: 2,
    );
    final conn = DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 200));
    final store = RecordingStore(dir);
    final s = SyncController(conn, store);
    final audio = FakeAudioBackend();
    final shared = <String>[];
    await t.pumpWidget(
      DictulaApp(
        central: c,
        connection: conn,
        sync: s,
        audioBackend: () => audio,
        share: (path) async => shared.add(path),
      ),
    );
    await settleUntil(t, 30, () => find.text('Synchronisiert').evaluate().isNotEmpty);
    expect(find.text('Synchronisiert'), findsOneWidget);
    await t.tap(find.text('Synchronisiert'));
    await settleUntil(t, 5, () => find.text('TRANSKRIPT').evaluate().isNotEmpty && audio.loaded != null);
    expect(find.text('TRANSKRIPT'), findsOneWidget);
    expect(audio.loaded, endsWith('dictula_r000001.opus'));
    await t.tap(find.byTooltip('Teilen'));
    await settle(t, 2);
    expect(shared.single, endsWith('dictula_r000001.opus'));
    await t.tap(find.text('Löschen'));
    await settle(t, 3);
    await t.tap(find.descendant(of: find.byType(AlertDialog), matching: find.text('Löschen')));
    await settleUntil(t, 50, () => find.text('Noch keine Aufnahmen').evaluate().isNotEmpty);
    expect(find.text('TRANSKRIPT'), findsNothing);
    expect(find.text('Noch keine Aufnahmen'), findsOneWidget);
    expect(audio.disposed, isTrue);
    conn.dispose();
    s.dispose();
  });
}
