/// Frame-Strom des Geräts `[len u16][Paket]…` (docs/flash-format.md) in Pakete zerlegen.
library;

import 'dart:typed_data';

List<Uint8List> splitFrameStream(Uint8List data) {
  final out = <Uint8List>[];
  var pos = 0;
  while (pos < data.length) {
    if (pos + 2 > data.length) throw const FormatException('abgeschnittener Frame-Kopf');
    final n = data[pos] | (data[pos + 1] << 8);
    if (n == 0 || pos + 2 + n > data.length) throw const FormatException('ungültiger Frame');
    out.add(Uint8List.sublistView(data, pos + 2, pos + 2 + n));
    pos += 2 + n;
  }
  return out;
}
