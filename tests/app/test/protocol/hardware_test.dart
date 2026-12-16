// Task_35: Hardware-Version in HELLO und Ladeflag in STATUS (Vektoren wie C und Python).
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/protocol/messages.dart';
import 'package:flutter_test/flutter_test.dart';

Uint8List hex(String s) =>
    Uint8List.fromList([for (var i = 0; i < s.length; i += 2) int.parse(s.substring(i, i + 2), radix: 16)]);

void main() {
  final v = jsonDecode(File('../vectors/protocol/frames.json').readAsStringSync()) as Map<String, dynamic>;

  test('HELLO mit Hardware V2', () {
    final h = v['hello_v2'] as Map<String, dynamic>;
    final f = h['fields'] as Map<String, dynamic>;
    final r = Hello.fromPayload(hex(h['bytes'] as String));
    expect([r.fw, r.hw], [f['fw'], f['hw']]);
    expect(r.isV2, isTrue);
  });

  test('HELLO älterer Firmware ohne hw-Byte gilt als V1', () {
    final b = hex((v['hello'] as Map<String, dynamic>)['bytes'] as String);
    final r = Hello.fromPayload(Uint8List.sublistView(b, 0, b.length - 1));
    expect(r.hw, Hello.hwV1);
    expect(r.isV2, isFalse);
  });

  test('STATUS-Bit 4: lädt', () {
    final p = Uint8List(17);
    p[15] = 0x10;
    expect(DeviceStatus.fromPayload(p).charging, isTrue);
    p[15] = 0x08;
    expect(DeviceStatus.fromPayload(p).charging, isFalse);
  });
}
