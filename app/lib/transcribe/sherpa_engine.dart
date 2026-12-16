/// Spracherkennung mit sherpa-onnx (Apache-2.0) und Parakeet-TDT v3 (NeMo-Transducer).
/// Läuft in einem eigenen Isolate, damit die Oberfläche flüssig bleibt.
library;

import 'dart:isolate';
import 'dart:typed_data';

import 'package:sherpa_onnx/sherpa_onnx.dart' as so;

import 'audio_prep.dart';
import 'denoise.dart';
import 'model_manager.dart';
import 'sherpa_denoiser.dart';

/// sherpa-onnx-Konfiguration je Modelltyp; Dateien liegen in [dir] (Namen wie im Katalog).
so.OfflineModelConfig modelConfigFor(AsrModelSpec spec, String dir, {int numThreads = 4}) => switch (spec.kind) {
  AsrKind.nemoTransducer => so.OfflineModelConfig(
    transducer: so.OfflineTransducerModelConfig(
      encoder: '$dir/encoder.int8.onnx',
      decoder: '$dir/decoder.int8.onnx',
      joiner: '$dir/joiner.int8.onnx',
    ),
    tokens: '$dir/tokens.txt',
    modelType: 'nemo_transducer',
    numThreads: numThreads,
    debug: false,
  ),
  // Quell- = Zielsprache Deutsch: Transkription statt Übersetzung; Satzzeichen an.
  AsrKind.canary => so.OfflineModelConfig(
    canary: so.OfflineCanaryModelConfig(
      encoder: '$dir/encoder.int8.onnx',
      decoder: '$dir/decoder.int8.onnx',
      srcLang: 'de',
      tgtLang: 'de',
      usePnc: true,
    ),
    tokens: '$dir/tokens.txt',
    numThreads: numThreads,
    debug: false,
  ),
};

/// Wie [transcribeSamplesSync], aber für ein beliebiges Katalogmodell.
String transcribeWithSpecSync(
  AsrModelSpec spec,
  String dir,
  Float32List samples, {
  String? libraryPath,
  int numThreads = 4,
}) {
  so.initBindings(libraryPath);
  return _decodeAll(
    so.OfflineRecognizer(so.OfflineRecognizerConfig(model: modelConfigFor(spec, dir, numThreads: numThreads))),
    samples,
  );
}

/// [denoiseModel]: Pfad zum DPDFNet-Modell, wenn „Rauschen entfernen“ an ist (Task_28); entrauscht
/// wird im selben Isolate vor dem Zerlegen in Segmente, nur bei lautem Hintergrund.
Future<String> transcribeWithSpec(
  AsrModelSpec spec,
  String dir,
  Float32List samples, {
  int numThreads = 4,
  String? denoiseModel,
}) => Isolate.run(() async {
  var input = samples;
  if (denoiseModel != null) {
    final d = SherpaDenoiser(denoiseModel);
    try {
      input = (await prepareSamples(samples, 16000, denoiser: d, enabled: true)).samples;
    } finally {
      d.free();
    }
  }
  return transcribeWithSpecSync(spec, dir, input, numThreads: numThreads);
});

String _decodeAll(so.OfflineRecognizer rec, Float32List samples) {
  try {
    final parts = <String>[];
    for (final seg in splitForAsr(samples, 16000)) {
      final s = rec.createStream();
      s.acceptWaveform(samples: Float32List.fromList(seg), sampleRate: 16000);
      rec.decode(s);
      final t = rec.getResult(s).text.trim();
      s.free();
      if (t.isNotEmpty) parts.add(t);
    }
    return tidyAsrText(parts.join(' '));
  } finally {
    rec.free();
  }
}

/// Glättet die Ausgabe (Canary setzt Leerzeichen vor Satzzeichen).
String tidyAsrText(String t) =>
    t.replaceAllMapped(RegExp(r'\s+([,.!?;:])'), (m) => m[1]!).replaceAll(RegExp(r'\s{2,}'), ' ').trim();

class SherpaModelPaths {
  const SherpaModelPaths(this.encoder, this.decoder, this.joiner, this.tokens);
  factory SherpaModelPaths.inDir(String d) =>
      SherpaModelPaths('$d/encoder.int8.onnx', '$d/decoder.int8.onnx', '$d/joiner.int8.onnx', '$d/tokens.txt');
  final String encoder, decoder, joiner, tokens;
}

/// Transkribiert 16-kHz-Mono-Samples (in Segmenten ≤ 30 s) und fügt die Texte zusammen.
/// [libraryPath]: nur für Host-Tests (Windows-DLL); auf Android findet das Paket die Bibliothek selbst.
String transcribeSamplesSync(SherpaModelPaths m, Float32List samples, {String? libraryPath, int numThreads = 4}) {
  so.initBindings(libraryPath);
  final config = so.OfflineRecognizerConfig(
    model: so.OfflineModelConfig(
      transducer: so.OfflineTransducerModelConfig(encoder: m.encoder, decoder: m.decoder, joiner: m.joiner),
      tokens: m.tokens,
      modelType: 'nemo_transducer',
      numThreads: numThreads,
      debug: false,
    ),
  );
  return _decodeAll(so.OfflineRecognizer(config), samples);
}

Future<String> transcribeSamples(SherpaModelPaths m, Float32List samples, {int numThreads = 4}) =>
    Isolate.run(() => transcribeSamplesSync(m, samples, numThreads: numThreads));
