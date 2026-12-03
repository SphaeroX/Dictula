// Vorbereitung für die Spracherkennung: Ogg lesen, 48 → 16 kHz, Segmentierung.
// Testorakel: docs/research/Task_17-asr-vorrecherche.md (Abschnitt Testorakel).
import 'dart:math' as math;
import 'dart:typed_data';

import 'package:dictula/export/ogg_opus.dart';
import 'package:dictula/transcribe/audio_prep.dart';
import 'package:flutter_test/flutter_test.dart';

Float32List sine(double f, int rate, int n, {double amp = 0.5}) =>
    Float32List.fromList([for (var i = 0; i < n; i++) amp * math.sin(2 * math.pi * f * i / rate)]);

double rms(Float32List x, [int skip = 0]) {
  var s = 0.0;
  for (var i = skip; i < x.length - skip; i++) {
    s += x[i] * x[i];
  }
  return math.sqrt(s / (x.length - 2 * skip));
}

void main() {
  test('Ogg Opus lesen: Pakete und Pre-Skip zurück (Rundreise mit dem Schreiber)', () {
    final packets = [for (var i = 0; i < 300; i++) Uint8List.fromList(List.filled(1 + (i * 37) % 600, i & 0xFF))];
    final ogg = buildOggOpus(packets, preskip: 312, serial: 9, tags: [('A', 'b')]);
    final r = readOggOpus(ogg);
    expect(r.preskip, 312);
    expect(r.packets.length, packets.length);
    for (var i = 0; i < packets.length; i++) {
      expect(r.packets[i], packets[i], reason: 'Paket $i');
    }
  });

  test('kaputte Ogg-Datei wird erkannt', () {
    expect(() => readOggOpus(Uint8List.fromList([1, 2, 3, 4])), throwsFormatException);
  });

  test('48 → 16 kHz: Länge n/3, 1 kHz bleibt (±0,2 dB), 12 kHz wird unterdrückt (≥ 40 dB)', () {
    final pass = resample48kTo16k(sine(1000, 48000, 48000));
    expect(pass.length, 16000);
    final ref = 0.5 / math.sqrt2;
    expect(20 * math.log(rms(pass, 200) / ref) / math.ln10, closeTo(0, 0.2));
    final stop = resample48kTo16k(sine(12000, 48000, 48000));
    expect(20 * math.log(rms(stop, 200) / ref) / math.ln10, lessThan(-40));
  });

  test('PCM16 → Float im Bereich −1 … 1', () {
    final f = pcm16ToFloat(Int16List.fromList([0, 32767, -32768, 16384]));
    expect(f[0], 0);
    expect(f[1], closeTo(1, 1e-4));
    expect(f[2], -1);
    expect(f[3], closeTo(0.5, 1e-4));
  });

  test('Segmente ≤ 30 s, Schnitt in der leisesten Stelle der letzten 5 s, nichts geht verloren', () {
    const rate = 16000;
    final n = rate * 70;
    final x = Float32List(n);
    for (var i = 0; i < n; i++) {
      x[i] = 0.3 * math.sin(2 * math.pi * 300 * i / rate);
    }
    // Pause bei 27,0–27,4 s
    for (var i = 27 * rate; i < (27.4 * rate).round(); i++) {
      x[i] = 0;
    }
    final segs = splitForAsr(x, rate);
    expect(segs.fold<int>(0, (a, s) => a + s.length), n);
    expect(segs.every((s) => s.length <= 30 * rate), isTrue);
    final cut = segs.first.length / rate;
    expect(cut, inInclusiveRange(27.0, 27.4));
  });

  test('kurze Aufnahme bleibt ein Segment', () {
    expect(splitForAsr(Float32List(16000 * 5), 16000), hasLength(1));
  });
}
