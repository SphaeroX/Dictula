/// Rahmen des Sync-Protokolls v1 (docs/protocol.md, Abschnitt Rahmen).
library;

import 'dart:typed_data';

import 'crc32.dart';

const int magic0 = 0xD1;
const int magic1 = 0xC7;
const int protocolVersion = 1;
const int maxPayload = 4096;
const int respFlag = 0x80;
const int _header = 8; // Magic, version, type, seq, len
const int _overhead = _header + 4;

class Frame {
  const Frame(this.type, this.seq, this.payload);
  final int type;
  final int seq;
  final Uint8List payload;
}

Uint8List encodeFrame(int type, int seq, [Uint8List? payload]) {
  final p = payload ?? Uint8List(0);
  if (p.length > maxPayload) {
    throw ArgumentError.value(p.length, 'payload', 'länger als $maxPayload');
  }
  final out = Uint8List(_overhead + p.length);
  final bd = ByteData.sublistView(out);
  out[0] = magic0;
  out[1] = magic1;
  out[2] = protocolVersion;
  out[3] = type & 0xFF;
  bd.setUint16(4, seq & 0xFFFF, Endian.little);
  bd.setUint16(6, p.length, Endian.little);
  out.setRange(_header, _header + p.length, p);
  bd.setUint32(_header + p.length, crc32(Uint8List.sublistView(out, 2, _header + p.length)), Endian.little);
  return out;
}

/// Findet Rahmen in einem Bytestrom (USB: Logtext dazwischen, BLE: beliebig gestückelt).
/// Bei Magic-, Versions-, Längen- oder CRC-Fehler wird ein Byte übersprungen.
class FrameParser {
  final List<int> _buf = [];
  int rejected = 0;

  void reset() => _buf.clear();

  Iterable<Frame> feed(List<int> data) sync* {
    _buf.addAll(data);
    while (true) {
      final i = _buf.indexOf(magic0);
      if (i < 0) {
        _buf.clear();
        return;
      }
      if (i > 0) _buf.removeRange(0, i);
      if (_buf.length >= 2 && _buf[1] != magic1) {
        _buf.removeAt(0);
        continue;
      }
      if (_buf.length < _header) return;
      final version = _buf[2];
      final length = _buf[6] | (_buf[7] << 8);
      if (version != protocolVersion || length > maxPayload) {
        rejected++;
        _buf.removeAt(0);
        continue;
      }
      final total = _overhead + length;
      if (_buf.length < total) return;
      final body = Uint8List.fromList(_buf.sublist(2, _header + length));
      final c = _header + length;
      final crc = _buf[c] | (_buf[c + 1] << 8) | (_buf[c + 2] << 16) | (_buf[c + 3] << 24);
      if (crc32(body) != crc) {
        rejected++;
        _buf.removeAt(0);
        continue;
      }
      _buf.removeRange(0, total);
      yield Frame(body[1], body[2] | (body[3] << 8), Uint8List.sublistView(body, 6));
    }
  }
}
