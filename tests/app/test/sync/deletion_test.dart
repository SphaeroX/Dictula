// Löschen: lokal + DISCARD bei Verbindung, sonst vormerken und beim nächsten Sync nachholen.
import 'dart:io';

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/protocol/messages.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

List<List<int>> packets(int n) => [
  for (var i = 0; i < n; i++) [0x78, for (var k = 0; k < 30; k++) (i + k) & 0xFF],
];

void main() {
  late Directory dir;
  setUp(() {
    SharedPreferences.setMockInitialValues({});
    dir = Directory.systemTemp.createTempSync('dictula_del_');
  });
  tearDown(() => dir.deleteSync(recursive: true));

  Future<void> until(bool Function() c) async {
    for (var i = 0; i < 100 && !c(); i++) {
      await Future<void>.delayed(const Duration(milliseconds: 10));
    }
  }

  Future<(FakeCentral, DeviceConnection, SyncController)> synced() async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    c.devices['AA:BB']!
      ..addRecording(packets(10))
      ..addRecording(packets(10));
    final conn = DeviceConnection(
      c,
      DeviceRegistry(),
      timeout: const Duration(milliseconds: 150),
      retryInterval: const Duration(seconds: 30),
    );
    final s = SyncController(conn, RecordingStore(dir));
    await s.init();
    await conn.start();
    await until(() => s.lastResult != null);
    return (c, conn, s);
  }

  test('verbunden: lokal gelöscht und DISCARD an das Gerät', () async {
    final (c, conn, s) = await synced();
    final r = s.recordings.first;
    await s.deleteRecording(r);
    expect(s.recordings.map((x) => x.recId), [2]);
    expect(File('${dir.path}/${r.file}').existsSync(), isFalse);
    expect(c.devices['AA:BB']!.commands.last, cmdDiscard);
    expect(await s.store.pendingDiscards(), isEmpty);
    conn.dispose();
    s.dispose();
  });

  test('ohne Verbindung: vorgemerkt und beim nächsten Sync nachgeholt, nicht neu geholt', () async {
    final (c, conn, s) = await synced();
    // Aufnahme 1 liegt (z. B. nach Absturz vor COMMIT) noch auf dem Gerät
    final dev = c.devices['AA:BB']!;
    dev.recordings.first.synced = false;
    dev.dropConnection();
    await until(() => conn.state != LinkState.connected);
    c.advertising = false;
    final r = s.recordings.first;
    await s.deleteRecording(r);
    expect(s.recordings.map((x) => x.recId), [2]);
    expect(await s.store.pendingDiscards(), [1]);

    c.advertising = true;
    await s.syncNow();
    final live = c.devices['AA:BB']!;
    expect(live.commands, contains(cmdDiscard));
    expect(live.recordings.map((x) => x.recId), [2]);
    expect(s.recordings.map((x) => x.recId), [2]); // nicht erneut geholt
    expect(await s.store.pendingDiscards(), isEmpty);
    conn.dispose();
    s.dispose();
  });
}
