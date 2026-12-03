// Screen „Gerät & Energie“ (docs/design.md, abgenommen in Task_15): Zustände verbunden,
// nicht verbunden, Fehler, Kopplung löschen.
import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/settings/device_settings.dart';
import 'package:dictula/ui/settings/device_settings_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<void> settle(WidgetTester t, [int n = 12]) async {
    for (var i = 0; i < n; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 100));
    }
  }

  Future<(FakeCentral, DeviceConnection, DeviceSettings, List<String>)> pump(
    WidgetTester t, {
    bool reachable = true,
  }) async {
    t.view.physicalSize = const Size(390, 2000) * 2;
    t.view.devicePixelRatio = 2;
    addTearDown(t.view.reset);
    final c = FakeCentral()
      ..bonded.add('AA:BB')
      ..advertising = reachable;
    await t.runAsync(() => DeviceRegistry().save('AA:BB', 'Dictula-4892'));
    final conn = DeviceConnection(
      c,
      DeviceRegistry(),
      timeout: const Duration(milliseconds: 150),
      retryInterval: const Duration(seconds: 30),
    );
    await t.runAsync(conn.start);
    final s = DeviceSettings(conn);
    final calls = <String>[];
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: DeviceSettingsScreen(settings: s, onUnpaired: () => calls.add('unpaired')),
      ),
    );
    await settle(t);
    return (c, conn, s, calls);
  }

  testWidgets('verbunden: Abschnitte, Werte, Moduswechsel zeigt IMU-Einstellungen', (t) async {
    final (c, conn, _, _) = await pump(t);
    for (final s in ['GERÄT', 'AUFNAHME', 'ENERGIE', 'WARTUNG']) {
      expect(find.text(s), findsOneWidget);
    }
    expect(find.text('Verbunden'), findsOneWidget);
    expect(find.text('Build 8'), findsOneWidget);
    expect(find.text('1,0 s'), findsOneWidget);
    expect(find.textContaining('33 Tage'), findsOneWidget);
    expect(find.text('Empfindlichkeit'), findsNothing);
    await t.tap(find.text('Bewegung'));
    await settle(t);
    expect(c.devices['AA:BB']!.config[2], 1);
    expect(find.text('Empfindlichkeit'), findsOneWidget);
    expect(find.textContaining('52–74 Tage'), findsOneWidget);
    conn.dispose();
  });

  testWidgets('nicht verbunden: Banner, Akku-Knopf deaktiviert', (t) async {
    final (_, conn, _, _) = await pump(t, reachable: false);
    expect(find.text('Gerät nicht erreichbar'), findsOneWidget);
    final btn = t.widget<FilledButton>(find.widgetWithText(FilledButton, 'Akku ist voll'));
    expect(btn.onPressed, isNull);
    conn.dispose();
  });

  testWidgets('Fehler: Banner und „Erneut versuchen“', (t) async {
    final (c, conn, _, _) = await pump(t);
    c.devices['AA:BB']!.mute = true;
    await t.tap(find.text('Bewegung'));
    await settle(t, 20);
    expect(find.text('Schlafmodus nicht übertragen'), findsOneWidget);
    expect(find.text('Erneut versuchen'), findsOneWidget);
    c.devices['AA:BB']!.mute = false;
    await t.tap(find.text('Erneut versuchen'));
    await settle(t);
    expect(find.text('Schlafmodus nicht übertragen'), findsNothing);
    expect(c.devices['AA:BB']!.config[2], 1);
    conn.dispose();
  });

  testWidgets('Kopplung löschen: Dialog, Abbrechen, Löschen', (t) async {
    final (c, conn, _, calls) = await pump(t);
    await t.tap(find.text('Kopplung löschen'));
    await t.pumpAndSettle();
    expect(find.text('Kopplung löschen?'), findsOneWidget);
    await t.tap(find.text('Abbrechen'));
    await t.pumpAndSettle();
    expect(calls, isEmpty);
    await t.tap(find.text('Kopplung löschen'));
    await t.pumpAndSettle();
    await t.tap(find.descendant(of: find.byType(AlertDialog), matching: find.text('Löschen')));
    await settle(t);
    expect(calls, ['unpaired']);
    expect(c.bonded, isEmpty);
    conn.dispose();
  });
}
