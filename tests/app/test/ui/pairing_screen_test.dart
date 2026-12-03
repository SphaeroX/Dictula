// Pairing-/Einrichtungs-Screen (docs/design.md, Screens 6–9) mit Fake-Transport.
import 'package:dictula/ble/central.dart';
import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/ui/pairing/pairing_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

void main() {
  const now = 1796241600123;
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<(FakeCentral, DeviceConnection, List<String>)> pump(
    WidgetTester t, {
    FakeCentral? central,
    ThemeData? theme,
  }) async {
    final c = central ?? FakeCentral();
    final conn = DeviceConnection(c, DeviceRegistry(), now: () => now, timeout: const Duration(milliseconds: 200));
    final done = <String>[];
    await t.pumpWidget(
      MaterialApp(
        theme: theme ?? DictulaTheme.light(),
        home: PairingScreen(central: c, connection: conn, onDone: () => done.add('done')),
      ),
    );
    return (c, conn, done);
  }

  Future<void> settle(WidgetTester t) async {
    for (var i = 0; i < 10; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump();
    }
  }

  testWidgets('Schritt 1 erklärt die Geste', (t) async {
    await pump(t);
    expect(find.text('Dictula koppeln'), findsOneWidget);
    expect(find.textContaining('dreimal kurz'), findsOneWidget);
    expect(find.widgetWithText(FilledButton, 'Gerät suchen'), findsOneWidget);
    expect(find.widgetWithText(TextButton, 'Später'), findsOneWidget);
  });

  testWidgets('Suche → Gerät gefunden → koppeln → Erfolg mit Zeit', (t) async {
    final (c, conn, done) = await pump(t);
    await t.tap(find.text('Gerät suchen'));
    await settle(t);
    expect(find.text('Gerät gefunden'), findsOneWidget);
    expect(find.text('Dictula-4892'), findsOneWidget);
    await t.tap(find.text('Dictula-4892'));
    await settle(t);
    expect(find.text('Gekoppelt'), findsOneWidget);
    expect(find.textContaining('Uhrzeit wurde übertragen'), findsOneWidget);
    expect(c.devices['AA:BB']!.lastSetTimeMs, now);
    expect(conn.state, LinkState.connected);
    expect((await DeviceRegistry().load())!.id, 'AA:BB');
    // R2-Felder sind Platzhalter ohne Funktion (Task_18)
    expect(find.text('CLOUD-ABLAGE (OPTIONAL)'), findsOneWidget);
    await t.tap(find.text('Fertig'));
    expect(done, ['done']);
    conn.dispose();
  });

  testWidgets('Pairing-Fenster geschlossen → Fehler-Screen → erneut versuchen', (t) async {
    final c = FakeCentral()..pairingWindowOpen = false;
    final (_, conn, _) = await pump(t, central: c);
    await t.tap(find.text('Gerät suchen'));
    await settle(t);
    await t.tap(find.text('Dictula-4892'));
    await settle(t);
    expect(find.text('Kopplung fehlgeschlagen'), findsOneWidget);
    expect(find.text('Gerät lehnt neue Kopplung ab'), findsOneWidget);
    c.pairingWindowOpen = true;
    await t.tap(find.text('Erneut versuchen'));
    await settle(t);
    expect(find.text('Gerät gefunden'), findsOneWidget);
    conn.dispose();
  });

  testWidgets('kein Gerät in Reichweite → Hinweis auf die Geste', (t) async {
    final c = FakeCentral()..advertising = false;
    final (_, conn, _) = await pump(t, central: c);
    await t.tap(find.text('Gerät suchen'));
    await settle(t);
    expect(find.text('Kein Dictula gefunden'), findsOneWidget);
    expect(find.text('Erneut versuchen'), findsOneWidget);
    conn.dispose();
  });

  testWidgets('Bluetooth aus → Hinweis', (t) async {
    final c = FakeCentral()..problem = BleProblem.bluetoothOff;
    final (_, conn, _) = await pump(t, central: c);
    await t.tap(find.text('Gerät suchen'));
    await settle(t);
    expect(find.text('Bluetooth ist aus'), findsOneWidget);
    conn.dispose();
  });

  testWidgets('dunkles Theme: Hintergrund aus den Tokens', (t) async {
    final (_, conn, _) = await pump(t, theme: DictulaTheme.dark());
    final ctx = t.element(find.byType(PairingScreen));
    expect(Theme.of(ctx).colorScheme.surface, DictulaTheme.dark().colorScheme.surface);
    expect(find.text('Dictula koppeln'), findsOneWidget);
    conn.dispose();
  });
}
