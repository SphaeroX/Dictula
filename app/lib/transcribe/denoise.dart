/// Entrauschen vor der Spracherkennung (Task_28, docs/research/Task_28-entrauschen.md).
/// Volle Entrauschung verschlechtert die Erkennung (Research, Abschnitt Messung); deshalb nur bei
/// lautem Hintergrund (geschätzter SNR < [snrGateDb]) und mit begrenzter Dämpfung im Modell.
/// Die Originaldatei bleibt unverändert; bereinigt wird nur der Sample-Puffer für die Erkennung.
/// Fällt der Denoiser aus, läuft die Erkennung mit dem Original weiter.
library;

import 'dart:math' as math;
import 'dart:typed_data';

abstract interface class Denoiser {
  /// 16-kHz-Mono-Samples rein, bereinigte Samples gleicher Abtastrate raus.
  Future<Float32List> denoise(Float32List samples, int sampleRate);
}

/// Unter dieser Schätzung wird entrauscht (aus der synthetischen Messung im Research).
const double snrGateDb = 10;

/// Blockgröße und Vorlauf: Das Modell braucht ~0,5 s zum Einschwingen; der Vorlauf wird verworfen.
const int blockSeconds = 60;
const int preRollSeconds = 2;

class PreparedSamples {
  const PreparedSamples(this.samples, {this.denoised = false, this.error, this.snrDb});
  final Float32List samples;
  final bool denoised;
  final Object? error;

  /// Geschätzter SNR (nur berechnet, wenn Entrauschen eingeschaltet ist).
  final double? snrDb;
}

/// Grobe SNR-Schätzung aus 20-ms-Rahmen: N = 10. Perzentil, S = 90. Perzentil der Leistung,
/// 10·log10((S − N) / N). Braucht Sprechpausen; Stille oder rauschfreies Material → 99 dB.
double estimateSnrDb(Float32List samples, int sampleRate) {
  final frame = sampleRate ~/ 50;
  final n = samples.length ~/ frame;
  if (n < 2) return 99;
  final p = Float64List(n);
  for (var f = 0; f < n; f++) {
    var acc = 0.0;
    for (var i = f * frame; i < (f + 1) * frame; i++) {
      acc += samples[i] * samples[i];
    }
    p[f] = acc / frame;
  }
  p.sort();
  final noise = p[(n * 0.1).floor()];
  final speech = p[math.min(n - 1, (n * 0.9).floor())];
  if (noise < 1e-12) return 99;
  final ratio = (speech - noise) / noise;
  return 10 * math.log(math.max(ratio, 1e-10)) / math.ln10;
}

/// Wendet [denoiser] an, wenn [enabled], 16 kHz und der Hintergrund laut ist (< [gateDb]).
/// Lange Aufnahmen in Blöcken; die Länge bleibt die des Originals.
Future<PreparedSamples> prepareSamples(
  Float32List samples,
  int sampleRate, {
  required Denoiser? denoiser,
  required bool enabled,
  double gateDb = snrGateDb,
}) async {
  if (!enabled || denoiser == null || sampleRate != 16000 || samples.isEmpty) {
    return PreparedSamples(samples);
  }
  final snr = estimateSnrDb(samples, sampleRate);
  if (snr >= gateDb) return PreparedSamples(samples, snrDb: snr);
  try {
    final out = Float32List(samples.length);
    final block = blockSeconds * sampleRate;
    final pre = preRollSeconds * sampleRate;
    for (var start = 0; start < samples.length; start += block) {
      final end = math.min(samples.length, start + block);
      final from = math.max(0, start - pre);
      final res = await denoiser.denoise(Float32List.sublistView(samples, from, end), sampleRate);
      if (res.isEmpty) throw StateError('Denoiser lieferte nichts');
      final skip = start - from;
      final take = math.max(0, math.min(end - start, res.length - skip));
      out.setRange(start, start + take, res, skip);
    }
    return PreparedSamples(out, denoised: true, snrDb: snr);
  } catch (e) {
    return PreparedSamples(samples, error: e, snrDb: snr);
  }
}
