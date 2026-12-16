// Task_35: „Gerät & Energie“ mit Hardware V2: Version, Opus-Bitrate, keine IMU- und
// Akku-Schätzungs-Bedienung.
import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/settings/device_settings.dart';
import 'package:dictula/ui/settings/device_settings_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';
import '../support/fake_device.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<void> settle(WidgetTester t, [int n = 12]) async {
    for (var i = 0; i < n; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 100));
    }
  }

  Future<FakeCentral> pump(WidgetTester t, FakeDevice d) async {
    t.view.physicalSize = const Size(390, 2400) * 2;
    t.view.devicePixelRatio = 2;
    addTearDown(t.view.reset);
    final c = FakeCentral(devices: {'AA:BB': d})
      ..bonded.add('AA:BB')
      ..advertising = true;
    await t.runAsync(() => DeviceRegistry().save('AA:BB', 'Dictula-4892'));
    final conn = DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 150));
    await t.runAsync(conn.start);
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: DeviceSettingsScreen(settings: DeviceSettings(conn), onUnpaired: () {}),
      ),
    );
    await settle(t);
    return c;
  }

  testWidgets('V2: Hardware, Bitrate, Tiefschlaf mit Knopf, keine IMU, Akku gemessen', (t) async {
    final c = await pump(t, FakeDevice(hw: 1));
    expect(find.text('Hardware'), findsOneWidget);
    expect(find.text('V2'), findsOneWidget);
    expect(find.text('Audioqualität'), findsOneWidget);
    expect(find.text('24 kbps'), findsOneWidget);
    expect(find.text('Empfindlichkeit'), findsNothing);
    expect(find.text('Wecken durch'), findsNothing);
    expect(find.text('Akku ist voll'), findsNothing);
    expect(find.textContaining('kann die Spannung nicht messen'), findsNothing);
    expect(find.text('Bewegung'), findsNothing);
    expect(find.text('Tiefschlaf'), findsOneWidget);

    await t.tap(find.text('32 kbps'));
    await settle(t);
    expect(c.devices['AA:BB']!.config[7], 32);
  });

  testWidgets('V1: keine Bitrate (ältere Firmware), IMU-Einstellungen bleiben', (t) async {
    await pump(t, FakeDevice()..config[2] = 1);
    expect(find.text('V1'), findsOneWidget);
    expect(find.text('Audioqualität'), findsNothing);
    expect(find.text('Empfindlichkeit'), findsOneWidget);
    expect(find.text('Akku ist voll'), findsOneWidget);
  });
}
