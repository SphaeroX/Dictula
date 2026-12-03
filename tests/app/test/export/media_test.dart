// Frame-Strom → Ogg Opus / WAV, byte-gleich zum CLI (tests/vectors/audio/).
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/export/adpcm.dart';
import 'package:dictula/export/frame_stream.dart';
import 'package:dictula/export/ogg_opus.dart';
import 'package:dictula/export/wav.dart';
import 'package:flutter_test/flutter_test.dart';

Uint8List hex(String s) =>
    Uint8List.fromList([for (var i = 0; i < s.length; i += 2) int.parse(s.substring(i, i + 2), radix: 16)]);

void main() {
  test('Frame-Strom zerlegen', () {
    final s = Uint8List.fromList([2, 0, 0xAA, 0xBB, 1, 0, 0xCC]);
    expect(splitFrameStream(s), [
      [0xAA, 0xBB],
      [0xCC],
    ]);
    expect(() => splitFrameStream(Uint8List.fromList([5, 0, 1])), throwsFormatException);
    expect(() => splitFrameStream(Uint8List.fromList([0, 0])), throwsFormatException);
    expect(() => splitFrameStream(Uint8List.fromList([1])), throwsFormatException);
  });

  test('Ogg-CRC (RFC 3533) bekannter Wert', () {
    // CRC-32/OGG über "123456789" (Polynom 0x04C11DB7, Init 0, nicht reflektiert, kein XOR)
    expect(oggCrc(ascii.encode('123456789')), 0x89A1897F);
  });

  test('Ogg Opus byte-gleich zur CLI-Referenz', () {
    final ref = jsonDecode(File('../vectors/audio/ogg_opus_ref.json').readAsStringSync()) as Map<String, dynamic>;
    final packets = splitFrameStream(hex(ref['frame_stream'] as String));
    final tags = [for (final t in ref['tags'] as List) (t[0] as String, t[1] as String)];
    final ogg = buildOggOpus(packets, preskip: ref['preskip'] as int, serial: ref['serial'] as int, tags: tags);
    expect(ogg, hex(ref['ogg'] as String));
  });

  test('ADPCM-Frame dekodiert wie die Referenz (audioop)', () {
    final ref = jsonDecode(File('../vectors/audio/ima_adpcm_ref.json').readAsStringSync()) as Map<String, dynamic>;
    final codes = (ref['codes'] as List).cast<int>();
    final decoded = (ref['decoded'] as List).cast<int>();
    const n = 320;
    final frame = Uint8List(4 + n ~/ 2); // Header: pred 0, index 0
    for (var i = 0; i < n; i += 2) {
      frame[4 + i ~/ 2] = codes[i] | (codes[i + 1] << 4);
    }
    final pcm = adpcmDecodeFrames([frame]);
    expect(pcm.length, n);
    expect(pcm.toList(), decoded.sublist(0, n));
    expect(() => adpcmDecodeFrames([Uint8List(10)]), throwsFormatException);
  });

  test('WAV-Kopf 16 kHz mono 16 Bit', () {
    final w = buildWav(Int16List.fromList([1, -1, 300]), 16000);
    final b = ByteData.sublistView(w);
    expect(ascii.decode(w.sublist(0, 4)), 'RIFF');
    expect(b.getUint32(4, Endian.little), 36 + 6);
    expect(ascii.decode(w.sublist(8, 16)), 'WAVEfmt ');
    expect(b.getUint16(22, Endian.little), 1); // Kanäle
    expect(b.getUint32(24, Endian.little), 16000);
    expect(b.getUint16(34, Endian.little), 16);
    expect(ascii.decode(w.sublist(36, 40)), 'data');
    expect(b.getUint32(40, Endian.little), 6);
    expect(b.getInt16(44, Endian.little), 1);
    expect(b.getInt16(46, Endian.little), -1);
  });
}
