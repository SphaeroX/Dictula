// Firmware-Update über den Protokoll-Client (Task_19): Ablauf, Fortsetzen, falsche Prüfsumme.
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:dictula/ble/device_client.dart';
import 'package:flutter_test/flutter_test.dart';

import '../support/fake_device.dart';

void main() {
  final image = Uint8List.fromList(List.generate(20000, (i) => (i * 31 + 7) & 0xFF));
  const fast = Duration(milliseconds: 200);

  test('ganzes Image, Fortschritt bis 100 %, END ok', () async {
    final d = FakeDevice(maxWrite: 244);
    final progress = <int>[];
    await DeviceClient(d, timeout: fast).ota(image, chunk: 4092, onProgress: progress.add);
    expect(d.otaImage.toBytes(), image);
    expect(d.otaEnded, isTrue);
    expect(progress.last, image.length);
  });

  test('Gerät hat schon einen Teil desselben Images → Fortsetzen ab gemeldetem Offset', () async {
    final d = FakeDevice()
      ..otaSize = image.length
      ..otaSha = Uint8List.fromList(sha256.convert(image).bytes);
    d.otaImage.add(image.sublist(0, 8184));
    final progress = <int>[];
    await DeviceClient(d, timeout: fast).ota(image, chunk: 4092, onProgress: progress.add);
    expect(d.otaBegins, [8184]);
    expect(progress.first, 8184);
    expect(d.otaImage.toBytes(), image);
    expect(d.otaEnded, isTrue);
  });

  test('falsche Prüfsumme → DeviceError CRC_MISMATCH', () async {
    final d = FakeDevice()..otaCorrupt = true;
    await expectLater(
      DeviceClient(d, timeout: fast).ota(image, chunk: 4092),
      throwsA(isA<DeviceError>().having((e) => e.statusName, 'status', 'CRC_MISMATCH')),
    );
  });
}
