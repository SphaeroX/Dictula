/// Entrauschen mit sherpa-onnx (Apache-2.0) und DPDFNet baseline (Ceva, Apache-2.0), Task_28.
/// Dämpfungsgrenze 12 dB: volle Entrauschung schadet der Erkennung (Research, Messung).
/// Läuft im Isolate der Spracherkennung.
library;

import 'dart:typed_data';

import 'package:sherpa_onnx/sherpa_onnx.dart' as so;

import 'denoise.dart';

class SherpaDenoiser implements Denoiser {
  SherpaDenoiser(this.modelPath, {this.libraryPath, this.attenuationLimitDb = 12});

  final String modelPath;

  /// Nur für Host-Tests (Windows-DLL); auf Android findet das Paket die Bibliothek selbst.
  final String? libraryPath;
  final double attenuationLimitDb;
  so.OfflineSpeechDenoiser? _d;

  @override
  Future<Float32List> denoise(Float32List samples, int sampleRate) async {
    final d = _d ??= _create();
    final r = d.run(samples: samples, sampleRate: sampleRate);
    if (r.sampleRate != sampleRate || r.samples.isEmpty) {
      throw StateError('Entrauschen fehlgeschlagen (Rate ${r.sampleRate}, ${r.samples.length} Samples)');
    }
    // DPDFNet hält die Länge, liefert bei sehr kurzen Eingaben aber 640 Samples
    if (r.samples.length == samples.length) return r.samples;
    final out = Float32List(samples.length);
    out.setRange(0, r.samples.length < out.length ? r.samples.length : out.length, r.samples);
    return out;
  }

  so.OfflineSpeechDenoiser _create() {
    so.initBindings(libraryPath);
    return so.OfflineSpeechDenoiser(
      so.OfflineSpeechDenoiserConfig(
        model: so.OfflineSpeechDenoiserModelConfig(
          dpdfnet: so.OfflineSpeechDenoiserDpdfNetModelConfig(model: modelPath, attenuationLimitDb: attenuationLimitDb),
          numThreads: 1,
          debug: false,
        ),
      ),
    );
  }

  void free() {
    _d?.free();
    _d = null;
  }
}
