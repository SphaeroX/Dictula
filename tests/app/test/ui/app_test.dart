// App-Gerüst: ohne gekoppeltes Gerät Einrichtung, sonst Startscreen mit Geräte-Pille.
import 'dart:async';

import 'package:dictula/app.dart';
import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<void> settle(WidgetTester t) async {
    for (var i = 0; i < 10; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 100));
    }
  }

  DeviceConnection conn(FakeCentral c) =>
      DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 200));

  testWidgets('erster Start → Einrichtung; „Später“ → Startscreen „Kein Gerät“', (t) async {
    final c = FakeCentral();
    final k = conn(c);
    await t.pumpWidget(DictulaApp(central: c, connection: k));
    await settle(t);
    expect(find.text('Dictula koppeln'), findsOneWidget);
    await t.tap(find.text('Später'));
    await settle(t);
    expect(find.text('Aufnahmen'), findsWidgets);
    expect(find.text('Kein Gerät'), findsOneWidget);
    k.dispose();
  });

  testWidgets('gekoppeltes Gerät → Startscreen verbindet automatisch', (t) async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final k = conn(c);
    await t.pumpWidget(DictulaApp(central: c, connection: k));
    await settle(t);
    expect(find.text('Aufnahmen'), findsWidgets);
    expect(find.text('Dictula-4892 · verbunden'), findsOneWidget);
    expect(c.devices['AA:BB']!.lastSetTimeMs, isNotNull);
    k.dispose();
  });

  testWidgets('Einstellungen → Gerät koppeln öffnet die Einrichtung', (t) async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final k = conn(c);
    await t.pumpWidget(DictulaApp(central: c, connection: k));
    await settle(t);
    await t.tap(find.byTooltip('Einstellungen'));
    await settle(t);
    await t.tap(find.text('Neu koppeln'));
    await settle(t);
    expect(find.text('Dictula koppeln'), findsOneWidget);
    k.dispose();
  });

  testWidgets('Einstellungen → Gerät & Energie öffnet den Screen mit Gerätewerten', (t) async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final k = conn(c);
    await t.pumpWidget(DictulaApp(central: c, connection: k));
    await settle(t);
    await t.tap(find.byTooltip('Einstellungen'));
    await settle(t);
    await t.tap(find.text('Gerät & Energie'));
    await settle(t);
    expect(find.text('GERÄT'), findsOneWidget);
    expect(find.text('Build 8'), findsOneWidget);
    k.dispose();
  });

  testWidgets('Gerät nicht erreichbar → Startscreen sofort, Verbindung läuft im Hintergrund', (t) async {
    final c = FakeCentral()..bonded.add('AA:BB');
    c.connectGate = Completer<void>();
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final k = conn(c);
    await t.pumpWidget(DictulaApp(central: c, connection: k));
    await settle(t);
    expect(find.text('Aufnahmen'), findsWidgets);
    expect(find.text('Dictula koppeln'), findsNothing);
    c.connectGate!.complete();
    await settle(t);
    expect(find.text('Dictula-4892 · verbunden'), findsOneWidget);
    k.dispose();
  });
}
