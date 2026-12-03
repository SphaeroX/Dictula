// Zeile „Firmware-Update“ im Screen „Gerät & Energie“ (Task_19).
import 'dart:typed_data';

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/settings/firmware_update.dart';
import 'package:dictula/ui/settings/firmware_update_tile.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  testWidgets('Datei wählen → Fortschritt → „Build 8 → 9“', (t) async {
    final c = FakeCentral()..bonded.add('AA:BB');
    c.devices['AA:BB']!.restartAfterOta = true;
    await t.runAsync(() => DeviceRegistry().save('AA:BB', 'Dictula-4892'));
    final conn = DeviceConnection(
      c,
      DeviceRegistry(),
      timeout: const Duration(milliseconds: 150),
      retryInterval: const Duration(milliseconds: 50),
    );
    await t.runAsync(conn.start);
    final img = Uint8List.fromList([0xE9, for (var i = 1; i < 20000; i++) i & 0xFF]);
    final u = FirmwareUpdate(conn, pick: () async => img, reconnectTimeout: const Duration(seconds: 2));
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: Scaffold(body: FirmwareUpdateTile(update: u)),
      ),
    );
    expect(find.text('Firmware-Update'), findsOneWidget);
    expect(find.text('Datei wählen'), findsOneWidget);
    await t.tap(find.text('Datei wählen'));
    for (var i = 0; i < 40 && u.step != FirmwareStep.done; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 30)));
      await t.pump(const Duration(milliseconds: 50));
    }
    expect(find.text('Aktualisiert: Build 8 → 9'), findsOneWidget);
    conn.dispose();
  });
}
