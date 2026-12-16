// Echte Entrauschung (sherpa-onnx, DPDFNet baseline, 12 dB Dämpfungsgrenze) auf der synthetischen
// Referenz tests/vectors/asr/diktat_tts_de.wav mit weißem Rauschen (xorshift32, Seed 28) bei 0 dB.
// Testorakel aus docs/research/Task_28-entrauschen.md: SI-SDR steigt um mindestens 5 dB.
// Nur mit Modell (8,8 MB):
//   DICTULA_DENOISE_MODEL=<pfad>/dpdfnet_baseline.onnx flutter test test/transcribe/denoise_integration_test.dart
import 'dart:io';
import 'dart:math' as math;
import 'dart:typed_data';

import 'package:dictula/transcribe/denoise.dart';
import 'package:dictula/transcribe/sherpa_denoiser.dart';
import 'package:flutter_test/flutter_test.dart';

import 'sherpa_integration_test.dart' show hostLibrary, readWav16k;

final String? model = Platform.environment['DICTULA_DENOISE_MODEL'];

double siSdr(Float32List est, Float32List ref) {
  final n = math.min(est.length, ref.length);
  var dot = 0.0, rr = 0.0;
  for (var i = 0; i < n; i++) {
    dot += est[i] * ref[i];
    rr += ref[i] * ref[i];
  }
  final a = dot / rr;
  var s = 0.0, e = 0.0;
  for (var i = 0; i < n; i++) {
    final t = a * ref[i];
    s += t * t;
    e += (est[i] - t) * (est[i] - t);
  }
  return 10 * math.log(s / e) / math.ln10;
}

Float32List withNoise(Float32List clean, double snrDb, int seed) {
  var x = seed;
  final noise = Float32List(clean.length);
  for (var i = 0; i < clean.length; i++) {
    x ^= (x << 13) & 0xFFFFFFFF;
    x ^= x >> 17;
    x ^= (x << 5) & 0xFFFFFFFF;
    noise[i] = (x & 0xFFFFFFFF) / 0xFFFFFFFF * 2 - 1;
  }
  double pow(Float32List v) => v.fold<double>(0, (a, s) => a + s * s) / v.length;
  final g = math.sqrt(pow(clean) / (pow(noise) * math.pow(10, snrDb / 10)));
  return Float32List.fromList([for (var i = 0; i < clean.length; i++) clean[i] + g * noise[i]]);
}

void main() {
  test('DPDFNet (12 dB): SI-SDR +5 dB bei weißem Rauschen 0 dB, Länge und Rate bleiben', () async {
    final clean = readWav16k('../vectors/asr/diktat_tts_de.wav');
    final noisy = withNoise(clean, 0, 28);
    final d = SherpaDenoiser(model!, libraryPath: hostLibrary());
    final out = await d.denoise(noisy, 16000);
    d.free();
    expect(out.length, noisy.length);
    final gain = siSdr(out, clean) - siSdr(noisy, clean);
    // ignore: avoid_print
    print('SI-SDR: ${siSdr(noisy, clean).toStringAsFixed(1)} → ${siSdr(out, clean).toStringAsFixed(1)} dB');
    expect(gain, greaterThanOrEqualTo(5));
    // Der Weg durch prepareSamples entrauscht dieses Material (Schätzung < 10 dB)
    final r = await prepareSamples(
      noisy,
      16000,
      denoiser: SherpaDenoiser(model!, libraryPath: hostLibrary()),
      enabled: true,
    );
    expect(r.denoised, isTrue);
    expect(r.samples.length, noisy.length);
  }, skip: model == null ? 'DICTULA_DENOISE_MODEL nicht gesetzt' : false);
}
