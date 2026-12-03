/// Audio für die Spracherkennung vorbereiten: Ogg Opus lesen (eigenes Format, RFC 7845),
/// 48 → 16 kHz mit Tiefpass, PCM16 → Float, Segmente ≤ 30 s an leisen Stellen.
/// Theorie und Testorakel: docs/research/Task_17-asr-vorrecherche.md.
library;

import 'dart:math' as math;
import 'dart:typed_data';

class OggOpusData {
  OggOpusData(this.preskip, this.head, this.packets);
  final int preskip;

  /// OpusHead-Paket (für den Decoder als Codec-Konfiguration).
  final Uint8List head;
  final List<Uint8List> packets;
}

/// Zerlegt eine Ogg-Opus-Datei in OpusHead und Audio-Pakete (OpusTags wird übersprungen).
OggOpusData readOggOpus(Uint8List ogg) {
  final all = <Uint8List>[];
  final cur = BytesBuilder(copy: false);
  var pos = 0;
  while (pos < ogg.length) {
    if (pos + 27 > ogg.length ||
        ogg[pos] != 0x4F ||
        ogg[pos + 1] != 0x67 ||
        ogg[pos + 2] != 0x67 ||
        ogg[pos + 3] != 0x53) {
      throw const FormatException('keine Ogg-Seite');
    }
    final nseg = ogg[pos + 26];
    final lacing = ogg.sublist(pos + 27, pos + 27 + nseg);
    var p = pos + 27 + nseg;
    for (final l in lacing) {
      if (p + l > ogg.length) throw const FormatException('Ogg-Seite abgeschnitten');
      cur.add(Uint8List.sublistView(ogg, p, p + l));
      p += l;
      if (l < 255) all.add(cur.takeBytes());
    }
    pos = p;
  }
  if (all.length < 2 || String.fromCharCodes(all[0].sublist(0, 8)) != 'OpusHead') {
    throw const FormatException('kein Ogg Opus');
  }
  final preskip = all[0][10] | (all[0][11] << 8);
  return OggOpusData(preskip, all[0], all.sublist(2));
}

Float32List pcm16ToFloat(Int16List pcm) {
  final out = Float32List(pcm.length);
  for (var i = 0; i < pcm.length; i++) {
    out[i] = pcm[i] / 32768.0;
  }
  return out;
}

/// Tiefpass-FIR (Hann-gefenstertes sinc, 95 Taps, Grenze 7 kHz bei 48 kHz).
final Float64List _fir = () {
  const n = 95;
  const fc = 7000 / 48000;
  final h = Float64List(n);
  var sum = 0.0;
  for (var i = 0; i < n; i++) {
    final m = i - (n - 1) / 2;
    final sinc = m == 0 ? 2 * fc : math.sin(2 * math.pi * fc * m) / (math.pi * m);
    final w = 0.5 - 0.5 * math.cos(2 * math.pi * i / (n - 1));
    h[i] = sinc * w;
    sum += h[i];
  }
  for (var i = 0; i < n; i++) {
    h[i] /= sum;
  }
  return h;
}();

/// 48 kHz → 16 kHz (Faktor 3), Länge n ~/ 3, phasenrichtig (Filterverzug ausgeglichen).
Float32List resample48kTo16k(Float32List x) {
  final out = Float32List(x.length ~/ 3);
  const half = 47;
  for (var o = 0; o < out.length; o++) {
    final c = o * 3;
    var acc = 0.0;
    for (var k = 0; k < _fir.length; k++) {
      final i = c + k - half;
      if (i >= 0 && i < x.length) acc += _fir[k] * x[i];
    }
    out[o] = acc;
  }
  return out;
}

/// Teilt in Segmente ≤ [maxS]; geschnitten wird in der leisesten 20-ms-Stelle der letzten
/// [searchS] Sekunden vor der Grenze (Parakeet/Whisper arbeiten am besten mit ≤ 30 s).
List<Float32List> splitForAsr(Float32List x, int rate, {double maxS = 30, double searchS = 5}) {
  final maxN = (maxS * rate).round();
  final win = rate ~/ 50;
  final out = <Float32List>[];
  var start = 0;
  while (x.length - start > maxN) {
    final from = start + ((maxS - searchS) * rate).round();
    final to = start + maxN - win;
    var best = to;
    var bestE = double.infinity;
    for (var s = from; s <= to; s += win ~/ 2) {
      var e = 0.0;
      for (var i = s; i < s + win; i++) {
        e += x[i] * x[i];
      }
      if (e < bestE) {
        bestE = e;
        best = s;
      }
    }
    final cut = best + win ~/ 2;
    out.add(Float32List.sublistView(x, start, cut));
    start = cut;
  }
  out.add(Float32List.sublistView(x, start));
  return out;
}
