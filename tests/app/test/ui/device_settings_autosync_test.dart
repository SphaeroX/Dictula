// Task_24: Schalter „Automatisch synchronisieren“ in „Gerät & Energie“.
import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/settings/device_settings.dart';
import 'package:dictula/ui/settings/device_settings_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:dictula/wake/auto_sync.dart';
import 'package:dictula/wake/wake_source.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';
import '../support/fake_wake_source.dart';

const title = 'Automatisch synchronisieren';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<void> settle(WidgetTester t, [int n = 12]) async {
    for (var i = 0; i < n; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 100));
    }
  }

  Future<AutoSync> pump(WidgetTester t, FakeWakeSource src) async {
    t.view.physicalSize = const Size(390, 2600) * 2;
    t.view.devicePixelRatio = 2;
    addTearDown(t.view.reset);
    final c = FakeCentral()..bonded.add('AA:BB');
    await t.runAsync(() => DeviceRegistry().save('AA:BB', 'Dictula-4892'));
    final conn = DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 150));
    await t.runAsync(conn.start);
    final auto = AutoSync(src);
    await t.runAsync(auto.load);
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: DeviceSettingsScreen(settings: DeviceSettings(conn), onUnpaired: () {}, autoSync: auto),
      ),
    );
    await settle(t);
    return auto;
  }

  testWidgets('Schalter mit Akku-Hinweis, Standard aus; Einschalten ordnet das Gerät zu', (t) async {
    final src = FakeWakeSource();
    final auto = await pump(t, src);
    expect(find.text(title), findsOneWidget);
    expect(find.textContaining('stromsparend'), findsOneWidget);
    expect(t.widget<SwitchListTile>(find.widgetWithText(SwitchListTile, title)).value, isFalse);
    await t.tap(find.text(title));
    await settle(t);
    expect(src.enabled, ['AA:BB']);
    expect(auto.enabled, isTrue);
    expect(t.widget<SwitchListTile>(find.widgetWithText(SwitchListTile, title)).value, isTrue);
    await t.tap(find.text(title));
    await settle(t);
    expect(src.disableCalls, 1);
    expect(auto.enabled, isFalse);
  });

  testWidgets('Gerät nicht gefunden: Schalter bleibt aus, Hinweis auf den Kurzklick', (t) async {
    final src = FakeWakeSource()..enableResult = WakeEnableResult.notFound;
    await pump(t, src);
    await t.tap(find.text(title));
    await settle(t);
    expect(t.widget<SwitchListTile>(find.widgetWithText(SwitchListTile, title)).value, isFalse);
    expect(find.textContaining('Kurzklick'), findsWidgets);
  });

  testWidgets('ohne Unterstützung fehlt der Schalter', (t) async {
    await pump(t, FakeWakeSource()..isSupported = false);
    expect(find.text(title), findsNothing);
  });
}
