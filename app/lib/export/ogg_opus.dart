/// Opus-Pakete verlustfrei als Ogg Opus (RFC 7845), byte-gleich zu tools/dictula_cli/media.py.
library;

import 'dart:convert';
import 'dart:typed_data';

final Uint32List _table = () {
  final t = Uint32List(256);
  for (var i = 0; i < 256; i++) {
    var r = i << 24;
    for (var k = 0; k < 8; k++) {
      r = (r & 0x80000000) != 0 ? ((r << 1) ^ 0x04C11DB7) : (r << 1);
      r &= 0xFFFFFFFF;
    }
    t[i] = r;
  }
  return t;
}();

/// Ogg-CRC: Polynom 0x04C11DB7, Init 0, nicht reflektiert, kein Final-XOR (RFC 3533).
int oggCrc(List<int> data) {
  var crc = 0;
  for (final b in data) {
    crc = ((crc << 8) & 0xFFFFFFFF) ^ _table[((crc >>> 24) ^ b) & 0xFF];
  }
  return crc;
}

Uint8List _page(int serial, int seq, int granule, int flags, List<Uint8List> packets) {
  final lacing = <int>[];
  for (final p in packets) {
    for (var i = 0; i < p.length ~/ 255; i++) {
      lacing.add(255);
    }
    lacing.add(p.length % 255);
  }
  if (lacing.length > 255) throw StateError('zu viele Segmente');
  final body = packets.fold<int>(0, (a, p) => a + p.length);
  final out = Uint8List(27 + lacing.length + body);
  final b = ByteData.sublistView(out);
  out.setAll(0, ascii.encode('OggS'));
  out[4] = 0;
  out[5] = flags;
  b.setInt64(6, granule, Endian.little);
  b.setUint32(14, serial, Endian.little);
  b.setUint32(18, seq, Endian.little);
  out[26] = lacing.length;
  out.setAll(27, lacing);
  var pos = 27 + lacing.length;
  for (final p in packets) {
    out.setAll(pos, p);
    pos += p.length;
  }
  b.setUint32(22, oggCrc(out), Endian.little);
  return out;
}

/// 20-ms-Pakete, mono, 16 kHz Eingang; [tags] in Reihenfolge als `KEY=Wert`.
Uint8List buildOggOpus(
  List<Uint8List> packets, {
  required int preskip,
  required int serial,
  List<(String, String)> tags = const [],
  int samplesPerPacket48k = 960,
}) {
  final head = ByteData(19);
  final h = head.buffer.asUint8List()..setAll(0, ascii.encode('OpusHead'));
  head
    ..setUint8(8, 1)
    ..setUint8(9, 1)
    ..setUint16(10, preskip, Endian.little)
    ..setUint32(12, 16000, Endian.little)
    ..setInt16(16, 0, Endian.little)
    ..setUint8(18, 0);
  final t = BytesBuilder()
    ..add(ascii.encode('OpusTags'))
    ..add(_u32(7))
    ..add(ascii.encode('dictula'))
    ..add(_u32(tags.length));
  for (final (k, v) in tags) {
    final c = utf8.encode('$k=$v');
    t
      ..add(_u32(c.length))
      ..add(c);
  }
  final out = BytesBuilder(copy: false)
    ..add(_page(serial, 0, 0, 0x02, [h]))
    ..add(_page(serial, 1, 0, 0, [t.toBytes()]));
  var seq = 2;
  var granule = 0;
  var i = 0;
  while (i < packets.length || seq == 2) {
    final batch = <Uint8List>[];
    var segs = 0;
    var size = 0;
    while (i < packets.length) {
      final p = packets[i];
      final need = p.length ~/ 255 + 1;
      if (batch.isNotEmpty && (segs + need > 255 || size + p.length > 4000)) break;
      batch.add(p);
      segs += need;
      size += p.length;
      i++;
    }
    granule += samplesPerPacket48k * batch.length;
    final last = i >= packets.length;
    out.add(_page(serial, seq, granule, last ? 0x04 : 0, batch));
    seq++;
  }
  return out.toBytes();
}

Uint8List _u32(int v) => (ByteData(4)..setUint32(0, v, Endian.little)).buffer.asUint8List();
