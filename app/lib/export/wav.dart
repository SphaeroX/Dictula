/// WAV (RIFF, PCM 16 Bit, mono).
library;

import 'dart:convert';
import 'dart:typed_data';

Uint8List buildWav(Int16List pcm, int rate) {
  final n = pcm.length * 2;
  final out = Uint8List(44 + n);
  final b = ByteData.sublistView(out);
  out.setAll(0, ascii.encode('RIFF'));
  b.setUint32(4, 36 + n, Endian.little);
  out.setAll(8, ascii.encode('WAVEfmt '));
  b
    ..setUint32(16, 16, Endian.little)
    ..setUint16(20, 1, Endian.little)
    ..setUint16(22, 1, Endian.little)
    ..setUint32(24, rate, Endian.little)
    ..setUint32(28, rate * 2, Endian.little)
    ..setUint16(32, 2, Endian.little)
    ..setUint16(34, 16, Endian.little);
  out.setAll(36, ascii.encode('data'));
  b.setUint32(40, n, Endian.little);
  for (var i = 0; i < pcm.length; i++) {
    b.setInt16(44 + i * 2, pcm[i], Endian.little);
  }
  return out;
}
