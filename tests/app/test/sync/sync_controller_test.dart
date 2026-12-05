import 'dart:io';

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

class FakeGuard implements BackgroundGuard {
  final List<String> calls = [];
  @override
  Future<void> start() async => calls.add('start');
  @override
  Future<void> stop() async => calls.add('stop');
}

List<List<int>> packets(int n) => [
  for (var i = 0; i < n; i++) [0x78, for (var k = 0; k < 40; k++) (i + k) & 0xFF],
];

void main() {
  late Directory dir;
  setUp(() {
    SharedPreferences.setMockInitialValues({});
    dir = Directory.systemTemp.createTempSync('dictula_ctrl_');
  });
  tearDown(() => dir.deleteSync(recursive: true));

  Future<(FakeCentral, DeviceConnection, SyncController, FakeGuard)> make({bool paired = true}) async {
    final c = FakeCentral();
    if (paired) {
      c.bonded.add('AA:BB');
      await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    }
    final conn = DeviceConnection(
      c,
      DeviceRegistry(),
      timeout: const Duration(milliseconds: 150),
      retryInterval: const Duration(milliseconds: 40),
    );
    final g = FakeGuard();
    final s = SyncController(conn, RecordingStore(dir), guard: g);
    return (c, conn, s, g);
  }

  Future<void> until(bool Function() cond) async {
    for (var i = 0; i < 100 && !cond(); i++) {
      await Future<void>.delayed(const Duration(milliseconds: 10));
    }
  }

  test('Auto-Sync bei Verbindung: Aufnahmen landen in der Liste, Guard an und aus', () async {
    final (c, conn, s, g) = await make();
    c.devices['AA:BB']!
      ..addRecording(packets(50))
      ..addRecording(packets(20));
    await s.init();
    await conn.start();
    await until(() => s.lastResult != null);
    expect(s.lastResult!.pulled, 2);
    expect(s.recordings.map((r) => r.recId), [1, 2]);
    expect(s.state, SyncState.idle);
    expect(g.calls, ['start', 'stop']);
    expect(s.lastSyncSummary, startsWith('2 Aufnahmen · '));
    expect(s.lastSyncSummary, contains('KB/s'));
    expect(c.devices['AA:BB']!.recordings.every((r) => r.synced), isTrue);
    conn.dispose();
    s.dispose();
  });

  test('vorhandene Dateien werden beim Start geladen', () async {
    final (c, conn, s, _) = await make();
    c.devices['AA:BB']!.addRecording(packets(5));
    await s.init();
    await conn.start();
    await until(() => s.lastResult != null);
    conn.dispose();
    s.dispose();
    final (_, conn2, s2, _) = await make();
    await s2.init();
    expect(s2.recordings, hasLength(1));
    conn2.dispose();
    s2.dispose();
  });

  test('manueller Sync ohne erreichbares Gerät → Zustand unreachable', () async {
    final (c, conn, s, g) = await make();
    c.advertising = false;
    await s.init();
    await conn.start();
    await s.syncNow();
    expect(s.state, SyncState.unreachable);
    expect(g.calls, isEmpty);
    conn.dispose();
    s.dispose();
  });

  test('Abbruch während des Syncs → Fehler, nach Reconnect vollständig', () async {
    final (c, conn, s, g) = await make();
    final dev = c.devices['AA:BB']!;
    dev.addRecording(packets(300));
    await s.init();
    await conn.start();
    // erste Verbindung bricht nach 2 READs ab
    final live = c.devices['AA:BB']!..dropAfterReads = 2;
    expect(live, isNot(same(dev)));
    await until(() => s.state == SyncState.failed || s.lastResult != null);
    await until(() => s.lastResult != null);
    expect(s.lastResult!.pulled, 1);
    expect(s.recordings, hasLength(1));
    expect(g.calls.where((x) => x == 'stop').length, g.calls.where((x) => x == 'start').length);
    conn.dispose();
    s.dispose();
  });

  test('Speicherstand des Geräts aus STATUS', () async {
    final (c, conn, s, _) = await make();
    c.devices['AA:BB']!.addRecording(packets(5));
    await s.init();
    await conn.start();
    await until(() => s.lastResult != null);
    final st = s.deviceStorage!;
    expect(st.usedPercent, 0); // nach dem Sync freigegeben
    expect(st.freeMinutes, greaterThan(100));
    conn.dispose();
    s.dispose();
  });

  test('Task_26: Auto-Sync lässt die Notiz offen, „Synchronisieren“ schließt sie ab', () async {
    final (c, conn, s, _) = await make();
    final dev = c.devices['AA:BB']!;
    dev.addRecording(packets(5)).open = true;
    await s.init();
    await conn.start();
    await until(() => s.lastResult != null);
    expect(dev.recordings.single.open, isTrue);
    expect(s.recordings, isEmpty);
    await s.syncNow();
    expect(dev.recordings.single.open, isFalse);
    expect(s.recordings.length, 1);
    conn.dispose();
    s.dispose();
  });
}
