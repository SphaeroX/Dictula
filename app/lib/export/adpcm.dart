/// Dictula-ADPCM-Frames (Header pred i16, index u8, pad; 320 Codes, Low-Nibble zuerst) → PCM.
library;

import 'dart:typed_data';

const _indexTable = [-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8];
const _stepTable = [
  7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, //
  73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, //
  449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, //
  2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, //
  9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
];

const int adpcmFrameBytes = 164;

Int16List adpcmDecodeFrames(List<Uint8List> frames) {
  final out = Int16List(frames.length * 320);
  var o = 0;
  for (final f in frames) {
    if (f.length != adpcmFrameBytes || f[2] > 88) throw const FormatException('ungültiger ADPCM-Frame');
    var pred = ByteData.sublistView(f).getInt16(0, Endian.little);
    var index = f[2];
    for (var i = 4; i < f.length; i++) {
      for (final code in [f[i] & 0x0F, f[i] >> 4]) {
        final step = _stepTable[index];
        var diff = step >> 3;
        if (code & 4 != 0) diff += step;
        if (code & 2 != 0) diff += step >> 1;
        if (code & 1 != 0) diff += step >> 2;
        pred = (code & 8 != 0 ? pred - diff : pred + diff).clamp(-32768, 32767);
        index = (index + _indexTable[code]).clamp(0, 88);
        out[o++] = pred;
      }
    }
  }
  return out;
}
