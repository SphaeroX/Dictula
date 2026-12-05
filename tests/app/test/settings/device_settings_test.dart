// Einstellungen „Gerät & Energie“ (Task_16): Laden, Wertebereiche, Übertragen, Fehler, offline.
import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/settings/device_settings.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<(FakeCentral, DeviceConnection, DeviceSettings)> make() async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final conn = DeviceConnection(
      c,
      DeviceRegistry(),
      timeout: const Duration(milliseconds: 150),
      retryInterval: const Duration(seconds: 30),
    );
    await conn.start();
    final s = DeviceSettings(conn);
    return (c, conn, s);
  }

  test('Wertebereiche wie in docs/protocol.md', () {
    expect(clampConfig(cfgHoldMsKey, 300), 500);
    expect(clampConfig(cfgHoldMsKey, 2500), 2000);
    expect(clampConfig(cfgAwakeWindowKey, 5), 15);
    expect(clampConfig(cfgAwakeWindowKey, 900), 600);
    expect(() => clampConfig(cfgSleepModeKey, 2), throwsArgumentError);
    expect(() => clampConfig(cfgImuThresholdKey, 3), throwsArgumentError);
    expect(() => clampConfig(cfgImuSourceKey, 1), throwsArgumentError); // Tippen noch nicht unterstützt
    expect(clampConfig(cfgImuThresholdKey, 2), 2);
  });

  test('lädt Werte, Firmware, Speicher und Akku', () async {
    final (_, conn, s) = await make();
    await s.load();
    expect(s.values[cfgHoldMsKey], 1000);
    expect(s.values[cfgSleepModeKey], 0);
    expect(s.firmware, 8);
    expect(s.storage!.usedPercent, 0);
    expect(s.offline, isFalse);
    conn.dispose();
  });

  test('setzen: Gerät speichert, Wert übernommen; Haltezeit wird begrenzt', () async {
    final (c, conn, s) = await make();
    await s.load();
    await s.set(cfgSleepModeKey, 1);
    expect(s.values[cfgSleepModeKey], 1);
    expect(c.devices['AA:BB']!.config[2], 1);
    await s.set(cfgHoldMsKey, 100);
    expect(s.values[cfgHoldMsKey], 500);
    expect(s.error, isNull);
    conn.dispose();
  });

  test('Übertragung scheitert → alter Wert bleibt, Fehler mit Schlüssel', () async {
    final (c, conn, s) = await make();
    await s.load();
    c.devices['AA:BB']!.mute = true;
    await s.set(cfgSleepModeKey, 1);
    expect(s.values[cfgSleepModeKey], 0);
    expect(s.error?.key, cfgSleepModeKey);
    expect(s.saving, isNull);
    c.devices['AA:BB']!.mute = false;
    await s.retry();
    expect(s.values[cfgSleepModeKey], 1);
    expect(s.error, isNull);
    conn.dispose();
  });

  test('offline: zuletzt gelesene Werte bleiben sichtbar', () async {
    final (c, conn, s) = await make();
    await s.load();
    await s.set(cfgAwakeWindowKey, 120);
    conn.dispose();
    final conn2 = DeviceConnection(
      FakeCentral()..advertising = false,
      DeviceRegistry(),
      timeout: const Duration(milliseconds: 100),
      retryInterval: const Duration(seconds: 30),
    );
    await conn2.start();
    final s2 = DeviceSettings(conn2);
    await s2.load();
    expect(s2.offline, isTrue);
    expect(s2.values[cfgAwakeWindowKey], 120);
    expect(s2.lastSeen, isNotNull);
    conn2.dispose();
  });

  test('Akku ist voll und Kopplung löschen', () async {
    final (c, conn, s) = await make();
    await s.load();
    c.devices['AA:BB']!.batteryPct = 40;
    expect(await s.batteryFull(), 100);
    final dev = c.devices['AA:BB']!;
    await s.unpair();
    expect(dev.unpaired, isTrue);
    expect(conn.state, LinkState.none);
    expect(c.bonded, isEmpty);
    conn.dispose();
  });

  test('Standby-Schätzung je Modus', () {
    expect(standbyText(0), contains('33 Tage'));
    expect(standbyText(1), contains('52–74 Tage'));
  });

  test('Notiz-Zeitfenster (Task_26): 0 = aus, sonst 1–60 min, wird geladen', () async {
    expect(clampConfig(cfgNoteTimeoutKey, 0), 0);
    expect(clampConfig(cfgNoteTimeoutKey, -3), 0);
    expect(clampConfig(cfgNoteTimeoutKey, 1), 1);
    expect(clampConfig(cfgNoteTimeoutKey, 90), 60);
    final (_, conn, s) = await make();
    await s.load();
    expect(s.values[cfgNoteTimeoutKey], 10);
    conn.dispose();
  });
}
