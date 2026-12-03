// Firmware-Update aus der App (Task_19): Datei wählen, übertragen, Neustart abwarten, Version prüfen.
import 'dart:typed_data';

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/settings/firmware_update.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

Uint8List image([int first = 0xE9]) => Uint8List.fromList([first, for (var i = 1; i < 30000; i++) (i * 7) & 0xFF]);

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<(FakeCentral, DeviceConnection)> connected() async {
    final c = FakeCentral()..bonded.add('AA:BB');
    c.devices['AA:BB']!.restartAfterOta = true;
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final conn = DeviceConnection(
      c,
      DeviceRegistry(),
      timeout: const Duration(milliseconds: 150),
      retryInterval: const Duration(milliseconds: 50),
    );
    await conn.start();
    return (c, conn);
  }

  FirmwareUpdate make(DeviceConnection conn, Uint8List? file) =>
      FirmwareUpdate(conn, pick: () async => file, reconnectTimeout: const Duration(seconds: 2));

  test('ganzer Ablauf: übertragen, Neustart, neue Build-Nummer', () async {
    final (_, conn) = await connected();
    final u = make(conn, image());
    final seen = <FirmwareStep>[];
    u.addListener(() => seen.add(u.step));
    await u.run();
    expect(u.step, FirmwareStep.done);
    expect(u.before, 8);
    expect(u.after, 9);
    expect(u.progress, 1.0);
    expect(seen, containsAllInOrder([FirmwareStep.transferring, FirmwareStep.restarting, FirmwareStep.done]));
    conn.dispose();
  });

  test('keine Datei gewählt → nichts passiert', () async {
    final (_, conn) = await connected();
    final u = make(conn, null);
    await u.run();
    expect(u.step, FirmwareStep.idle);
    conn.dispose();
  });

  test('falsche Datei → Fehler ohne Übertragung', () async {
    final (c, conn) = await connected();
    final u = make(conn, image(0x00));
    await u.run();
    expect(u.step, FirmwareStep.failed);
    expect(u.message, contains('keine Dictula-Firmware'));
    expect(c.devices['AA:BB']!.otaBegins, isEmpty);
    conn.dispose();
  });

  test('Prüfsumme falsch → Fehler, alte Firmware bleibt', () async {
    final (c, conn) = await connected();
    c.devices['AA:BB']!.otaCorrupt = true;
    final u = make(conn, image());
    await u.run();
    expect(u.step, FirmwareStep.failed);
    expect(u.message, contains('beschädigt'));
    conn.dispose();
  });

  test('ohne Verbindung → Hinweis', () async {
    final c = FakeCentral()..advertising = false;
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final conn = DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 100));
    await conn.start();
    final u = make(conn, image());
    await u.run();
    expect(u.step, FirmwareStep.failed);
    expect(u.message, contains('nicht verbunden'));
    conn.dispose();
  });
}
