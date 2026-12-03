import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

void main() {
  const now = 1796241600123;

  setUp(() => SharedPreferences.setMockInitialValues({}));

  DeviceConnection make(FakeCentral c) => DeviceConnection(
    c,
    DeviceRegistry(),
    now: () => now,
    retryInterval: const Duration(milliseconds: 30),
    timeout: const Duration(milliseconds: 100),
  );

  test('ohne gekoppeltes Gerät: Zustand none, kein Verbindungsversuch', () async {
    final c = FakeCentral();
    final conn = make(c);
    await conn.start();
    expect(conn.state, LinkState.none);
    expect(c.connectCalls, 0);
    conn.dispose();
  });

  test('gekoppeltes Gerät: verbindet beim Start und setzt die Zeit', () async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final conn = make(c);
    await conn.start();
    expect(conn.state, LinkState.connected);
    expect(conn.deviceName, 'Dictula-4892');
    expect(c.devices['AA:BB']!.lastSetTimeMs, now);
    expect(conn.status!.timeSynced, isTrue);
    conn.dispose();
  });

  test('Gerät nicht sichtbar: wiederholt, bis es wieder advertised', () async {
    final c = FakeCentral()
      ..bonded.add('AA:BB')
      ..advertising = false;
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final conn = make(c);
    await conn.start();
    expect(conn.state, LinkState.disconnected);
    c.advertising = true;
    await Future<void>.delayed(const Duration(milliseconds: 150));
    expect(conn.state, LinkState.connected);
    expect(c.connectCalls, greaterThan(1));
    conn.dispose();
  });

  test('Verbindungsabbruch → disconnected → automatisch wieder verbunden', () async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final conn = make(c);
    await conn.start();
    c.devices['AA:BB']!.dropConnection();
    await Future<void>.delayed(const Duration(milliseconds: 5));
    expect(conn.state, isNot(LinkState.connected));
    await Future<void>.delayed(const Duration(milliseconds: 150));
    expect(conn.state, LinkState.connected);
    expect(c.devices['AA:BB']!.lastSetTimeMs, now);
    conn.dispose();
  });

  test('vergessen löscht Bond und gespeichertes Gerät', () async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final conn = make(c);
    await conn.start();
    await conn.forget();
    expect(conn.state, LinkState.none);
    expect(c.bonded, isEmpty);
    expect(await DeviceRegistry().load(), isNull);
    conn.dispose();
  });
}
