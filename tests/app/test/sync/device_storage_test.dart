// Task_36: Speicheranzeige je Hardware. STATUS zählt auf V1 4-KB-Sektoren, auf V2 64-KB-Segmente
// (docs/protocol.md); die freie Zeit hängt an der Opus-Bitrate (CONFIG-Schlüssel 7).
import 'dart:typed_data';

import 'package:dictula/protocol/messages.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:flutter_test/flutter_test.dart';

DeviceStatus status(int total, int used, int free) {
  final b = ByteData(17)
    ..setUint8(0, 0)
    ..setUint16(1, total, Endian.little)
    ..setUint16(3, used, Endian.little)
    ..setUint16(5, free, Endian.little);
  return DeviceStatus.fromPayload(b.buffer.asUint8List());
}

void main() {
  test('V1: 4-KB-Sektoren, 16 kbps wie bisher', () {
    final s = DeviceStorage.fromStatus(status(4096, 1024, 3072));
    expect(s.usedPercent, 25);
    expect(s.freeMinutes, 3072 * 4096 ~/ 2100 ~/ 60);
  });

  test('V2: 64-KB-Segmente, Bitrate aus der Einstellung', () {
    final s = DeviceStorage.fromStatus(status(61424, 424, 61000), hw: Hello.hwV2, opusKbps: 24);
    expect(s.usedPercent, 1);
    expect(s.freeMinutes, 61000 * 65536 ~/ 3100 ~/ 60); // ~21 500 min = ~358 h
  });

  test('V2 ohne bekannte Bitrate nimmt den V2-Standard 24 kbps', () {
    final s = DeviceStorage.fromStatus(status(100, 0, 100), hw: Hello.hwV2);
    expect(s.freeMinutes, 100 * 65536 ~/ 3100 ~/ 60);
  });

  test('Bytes je Sekunde: kbps × 125 + 100 für die Längenfelder', () {
    expect(DeviceStorage.bytesPerSecondFor(16), 2100);
    expect(DeviceStorage.bytesPerSecondFor(32), 4100);
  });
}
