// Task_35: Hardware V2 im Einstellungsmodell (Version, Opus-Bitrate, Laden).
import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/protocol/messages.dart';
import 'package:dictula/settings/device_settings.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';
import '../support/fake_device.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<(DeviceSettings, FakeDevice)> loaded(FakeDevice d) async {
    final c = FakeCentral(devices: {'AA:BB': d})
      ..bonded.add('AA:BB')
      ..advertising = true;
    await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    final conn = DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 150));
    await conn.start();
    final s = DeviceSettings(conn);
    await s.load();
    return (s, d);
  }

  test('V2: Hardware erkannt, Opus-Bitrate gelesen, Laden angezeigt', () async {
    final (s, _) = await loaded(FakeDevice(hw: 1)..charging = true);
    expect(s.hw, Hello.hwV2);
    expect(s.isV2, isTrue);
    expect(s.values[cfgOpusKbpsKey], 24);
    expect(s.charging, isTrue);
  });

  test('V1: keine Opus-Einstellung bei älterer Firmware, kein Laden', () async {
    final (s, _) = await loaded(FakeDevice());
    expect(s.isV2, isFalse);
    expect(s.values.containsKey(cfgOpusKbpsKey), isFalse);
    expect(s.charging, isFalse);
  });

  test('Opus-Bitrate nur 16, 24 oder 32 kbps', () {
    expect(clampConfig(cfgOpusKbpsKey, 32), 32);
    expect(() => clampConfig(cfgOpusKbpsKey, 20), throwsArgumentError);
  });

  test('V2-Standby-Text nennt den Taster statt Bewegung', () {
    expect(standbyText(1, v2: true), contains('Knopf'));
    expect(standbyText(1, v2: true), isNot(contains('Bewegung')));
  });
}
