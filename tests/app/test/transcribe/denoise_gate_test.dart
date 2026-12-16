// Task_28: Entrauschen nur bei lautem Hintergrund (SNR-Schätzung < 10 dB) und in 60-s-Blöcken.
import 'dart:math' as math;
import 'dart:typed_data';

import 'package:dictula/transcribe/denoise.dart';
import 'package:flutter_test/flutter_test.dart';

class CountDenoiser implements Denoiser {
  final List<int> lengths = [];
  @override
  Future<Float32List> denoise(Float32List samples, int sampleRate) async {
    lengths.add(samples.length);
    return Float32List.fromList(samples);
  }
}

/// Weißes Rauschen (xorshift32) plus 300-Hz-Ton in 1-s-Stößen (50 % an), SNR über die ganze Datei.
Float32List bursts(double snrDb, {int seconds = 10, int seed = 28}) {
  const sr = 16000;
  final n = seconds * sr;
  var x = seed;
  double rnd() {
    x ^= (x << 13) & 0xFFFFFFFF;
    x ^= x >> 17;
    x ^= (x << 5) & 0xFFFFFFFF;
    return (x & 0xFFFFFFFF) / 0xFFFFFFFF * 2 - 1;
  }

  final noise = Float32List(n);
  for (var i = 0; i < n; i++) {
    noise[i] = rnd() * 0.05;
  }
  final pn = noise.fold<double>(0, (a, v) => a + v * v) / n;
  // Tonleistung im Mittel über die Datei = pn · 10^(snr/10); an 50 % der Zeit → doppelt so stark
  final pTone = pn * math.pow(10, snrDb / 10) * 2;
  final amp = math.sqrt(2 * pTone);
  final out = Float32List(n);
  for (var i = 0; i < n; i++) {
    final on = (i ~/ sr).isEven;
    out[i] = noise[i] + (on ? amp * math.sin(2 * math.pi * 300 * i / sr) : 0);
  }
  return out;
}

void main() {
  // Theorie: N ≈ Rauschleistung, S ≈ 2·Ton + Rauschen → Schätzung ≈ SNR + 3 dB
  for (final snr in [0.0, 10.0, 20.0]) {
    test('SNR-Schätzung bei $snr dB: SNR + 3 dB ± 1,5', () {
      expect(estimateSnrDb(bursts(snr), 16000), closeTo(snr + 3, 1.5));
    });
  }

  test('Stille ergibt sehr hohe Schätzung (kein Entrauschen)', () {
    expect(estimateSnrDb(Float32List(16000), 16000), greaterThanOrEqualTo(snrGateDb));
  });

  test('laut (Schätzung < 10 dB): entrauscht', () async {
    final d = CountDenoiser();
    final r = await prepareSamples(bursts(0), 16000, denoiser: d, enabled: true);
    expect(d.lengths, hasLength(1));
    expect(r.denoised, isTrue);
    expect(r.snrDb, lessThan(snrGateDb));
  });

  test('ruhig (Schätzung ≥ 10 dB): Original, Denoiser nicht gerufen', () async {
    final d = CountDenoiser();
    final input = bursts(20);
    final r = await prepareSamples(input, 16000, denoiser: d, enabled: true);
    expect(d.lengths, isEmpty);
    expect(r.samples, same(input));
    expect(r.denoised, isFalse);
  });

  test('150 s in 60-s-Blöcken mit 2 s Vorlauf: 3 Aufrufe, Länge bleibt', () async {
    final d = CountDenoiser();
    final input = bursts(0, seconds: 150);
    final r = await prepareSamples(input, 16000, denoiser: d, enabled: true);
    expect(d.lengths, [60 * 16000, 62 * 16000, 32 * 16000]);
    expect(r.samples.length, input.length);
    expect(r.samples[100 * 16000], input[100 * 16000]); // Vorlauf wird verworfen, nicht doppelt
  });

  test('leere Ausgabe eines Blocks: Original', () async {
    final r = await prepareSamples(bursts(0), 16000, denoiser: _Empty(), enabled: true);
    expect(r.denoised, isFalse);
    expect(r.error, isNotNull);
  });
}

class _Empty implements Denoiser {
  @override
  Future<Float32List> denoise(Float32List samples, int sampleRate) async => Float32List(0);
}
