// Task_24: main() und die Oberfläche rufen beide init(); ein Sync je Verbindung bleibt einer.
import 'dart:io';

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

List<List<int>> packets(int n) => [
  for (var i = 0; i < n; i++) [0x78, for (var k = 0; k < 40; k++) (i + k) & 0xFF],
];

void main() {
  late Directory dir;
  setUp(() {
    SharedPreferences.setMockInitialValues({});
    dir = Directory.systemTemp.createTempSync('dictula_init_');
  });
  tearDown(() => dir.deleteSync(recursive: true));

  test('init zweimal: ein Auto-Sync je Verbindung', () async {
    final c = FakeCentral()..bonded.add('AA:BB');
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    c.devices['AA:BB']!.addRecording(packets(10));
    final conn = DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 150));
    final s = SyncController(conn, RecordingStore(dir));
    await s.init();
    await s.init();
    var starts = 0;
    var last = s.state;
    s.addListener(() {
      if (s.state == SyncState.syncing && last != SyncState.syncing) starts++;
      last = s.state;
    });
    await conn.start();
    for (var i = 0; i < 100 && s.completedRuns == 0; i++) {
      await Future<void>.delayed(const Duration(milliseconds: 10));
    }
    await Future<void>.delayed(const Duration(milliseconds: 50));
    expect(s.completedRuns, 1);
    expect(starts, 1);
    conn.dispose();
  });
}
