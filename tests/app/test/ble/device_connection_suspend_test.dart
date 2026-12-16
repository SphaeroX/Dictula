// Task_24: Nach der Weck-Kette ohne Oberfläche trennt die App und versucht es nicht erneut.
import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<(FakeCentral, DeviceConnection)> make() async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final conn = DeviceConnection(
      c,
      DeviceRegistry(),
      retryInterval: const Duration(milliseconds: 20),
      timeout: const Duration(milliseconds: 100),
    );
    return (c, conn);
  }

  test('suspend trennt und plant keinen neuen Versuch', () async {
    final (c, conn) = await make();
    await conn.start();
    expect(conn.state, LinkState.connected);
    await conn.suspend();
    expect(conn.state, LinkState.disconnected);
    final calls = c.connectCalls;
    await Future<void>.delayed(const Duration(milliseconds: 100));
    expect(c.connectCalls, calls);
    expect(conn.state, LinkState.disconnected);
    conn.dispose();
  });

  test('suspend hält auch einen laufenden Wiederholungs-Takt an', () async {
    final (c, conn) = await make();
    c.advertising = false;
    await conn.start();
    await conn.suspend();
    final calls = c.connectCalls;
    await Future<void>.delayed(const Duration(milliseconds: 100));
    expect(c.connectCalls, calls);
    conn.dispose();
  });

  test('connect nach suspend nimmt die Arbeit wieder auf', () async {
    final (c, conn) = await make();
    await conn.start();
    await conn.suspend();
    expect(await conn.connect(), isTrue);
    expect(conn.state, LinkState.connected);
    // Abbruch danach wird wieder automatisch neu verbunden
    await c.devices['AA:BB']!.close();
    for (var i = 0; i < 50 && conn.state != LinkState.connected; i++) {
      await Future<void>.delayed(const Duration(milliseconds: 10));
    }
    await Future<void>.delayed(const Duration(milliseconds: 60));
    expect(conn.state, LinkState.connected);
    conn.dispose();
  });
}
