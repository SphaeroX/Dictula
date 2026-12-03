import 'package:dictula/ble/device_client.dart';
import 'package:dictula/protocol/messages.dart';
import 'package:flutter_test/flutter_test.dart';

import '../support/fake_device.dart';

void main() {
  const fast = Duration(milliseconds: 80);

  test('HELLO, SET_TIME, STATUS über gestückelte Writes und Notifications', () async {
    final dev = FakeDevice(maxWrite: 20);
    final c = DeviceClient(dev, timeout: fast);
    final h = await c.hello();
    expect(h.proto, 1);
    expect(h.bootId, 3);
    expect(await c.setTime(1796241600123), 2);
    expect(dev.lastSetTimeMs, 1796241600123);
    final s = await c.status();
    expect(s.timeSynced, isTrue);
    expect(dev.writeSizes.every((n) => n <= 20), isTrue);
    expect(dev.commands, [cmdHello, cmdSetTime, cmdStatus]);
    await c.close();
  });

  test('verlorene Antwort wird nach Timeout wiederholt', () async {
    final dev = FakeDevice()..dropNext = 1;
    final c = DeviceClient(dev, timeout: fast);
    final s = await c.status();
    expect(s.sectorsTotal, 4096);
    expect(dev.commands, [cmdStatus, cmdStatus]);
  });

  test('ohne Antwort nach allen Versuchen ProtocolException', () async {
    final dev = FakeDevice()..mute = true;
    final c = DeviceClient(dev, timeout: fast, retries: 3);
    await expectLater(c.hello(), throwsA(isA<ProtocolException>()));
    expect(dev.commands, hasLength(3));
  });

  test('Fehlerstatus wird als DeviceError gemeldet', () async {
    final dev = FakeDevice();
    final c = DeviceClient(dev, timeout: fast);
    await expectLater(c.config(99, 1), throwsA(isA<DeviceError>().having((e) => e.status, 'status', stBadArg)));
  });

  test('gleichzeitige Anfragen, Antworten in anderer Reihenfolge', () async {
    final dev = FakeDevice()..reorderBatch = 3;
    final c = DeviceClient(dev, timeout: const Duration(seconds: 2));
    final r = await Future.wait([c.config(cfgHoldMs), c.config(cfgSleepMode), c.config(cfgAwakeWindowS)]);
    expect(r, [1000, 0, 60]);
  });

  test('Verbindungsabbruch beendet offene Anfragen sofort', () async {
    final dev = FakeDevice()..mute = true;
    final c = DeviceClient(dev, timeout: const Duration(seconds: 5));
    final f = c.status();
    dev.dropConnection();
    await expectLater(f, throwsA(isA<ProtocolException>()));
    expect(c.isClosed, isTrue);
  });
}
