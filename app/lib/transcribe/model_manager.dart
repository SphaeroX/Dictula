/// Lädt das Spracherkennungsmodell beim ersten Bedarf (nicht im APK): Dateien einzeln per HTTP,
/// Fortsetzen per Range, SHA-256-Prüfung, erst danach unter dem endgültigen Namen.
library;

import 'dart:io';

import 'package:crypto/crypto.dart';

class ModelFile {
  const ModelFile(this.name, this.url, this.size, this.sha256);
  final String name;
  final String url;
  final int size;
  final String sha256;
}

/// Modelltyp für die Engine-Konfiguration (sherpa_engine.dart).
enum AsrKind { nemoTransducer, canary }

class AsrModelSpec {
  const AsrModelSpec({
    required this.name,
    required this.files,
    this.kind = AsrKind.nemoTransducer,
    this.label = '',
    this.summary = '',
  });
  final String name;
  final List<ModelFile> files;
  final AsrKind kind;

  /// Anzeigename in den Einstellungen.
  final String label;

  /// Kurzbeschreibung für die Einstellungen (Qualität, Tempo).
  final String summary;
  int get totalBytes => files.fold(0, (a, f) => a + f.size);
}

/// Standardmodell (freigegeben in Task_17): NVIDIA Parakeet-TDT-0.6b-v3, int8, für sherpa-onnx.
/// Lizenz CC-BY-4.0 (NVIDIA); Quelle: Hugging Face csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8.
const parakeetV3 = AsrModelSpec(
  name: 'parakeet-tdt-0.6b-v3-int8',
  label: 'Parakeet TDT v3 (Standard)',
  summary: 'Beste Qualität (FLEURS-de 5 % WER), schnell',
  files: [
    ModelFile(
      'encoder.int8.onnx',
      '$_hf/encoder.int8.onnx',
      652282294,
      '1afbe69c1ffdabee94755f42e4daf1d93549131a3da11356bda84fcef0f2c479',
    ),
    ModelFile(
      'decoder.int8.onnx',
      '$_hf/decoder.int8.onnx',
      11845274,
      '0222a86147299d4dee90edf95b6d13827edb42ad8b7c9cf0b2582f030937c0b5',
    ),
    ModelFile(
      'joiner.int8.onnx',
      '$_hf/joiner.int8.onnx',
      6355277,
      'cbd02f3696e9944970111fb439d9c3fd365a80374565f13f2b9c7007d253fc98',
    ),
    ModelFile(
      'tokens.txt',
      '$_hf/tokens.txt',
      93939,
      'd58544679ea4bc6ac563d1f545eb7d474bd6cfa467f0a6e2c1dc1c7d37e3c35d',
    ),
  ],
);

/// Kleines, schnelles Alternativmodell (Task_22): NVIDIA Canary-180M-Flash (en/de/es/fr), int8.
/// Lizenz CC-BY-4.0; Quelle: Hugging Face csukuangfj/sherpa-onnx-nemo-canary-180m-flash-en-es-de-fr-int8.
/// Größen und SHA-256 laut Hugging-Face-API, nachgerechnet am 2026-12-05.
const canary180m = AsrModelSpec(
  name: 'canary-180m-flash-int8',
  label: 'Canary 180M Flash (klein)',
  summary: 'Etwa ein Drittel so groß, etwas ungenauer',
  kind: AsrKind.canary,
  files: [
    ModelFile(
      'encoder.int8.onnx',
      '$_hfCanary/encoder.int8.onnx',
      132678643,
      '7a75b4e2a5857a6dcc0819503bbe3fad66943db4a3ccf21d3f27c633667d303f',
    ),
    ModelFile(
      'decoder.int8.onnx',
      '$_hfCanary/decoder.int8.onnx',
      74437848,
      'e41a2ab9c0c2fe81a1e8ade5a45fb02a74bc4db7d1f91b89a54a25e2cf79cba2',
    ),
    ModelFile(
      'tokens.txt',
      '$_hfCanary/tokens.txt',
      53555,
      '2dae6fc7815f9640645e0c765522b278ee0cef49b482d91f6913e334628d3e77',
    ),
  ],
);
const _hfCanary =
    'https://huggingface.co/csukuangfj/sherpa-onnx-nemo-canary-180m-flash-en-es-de-fr-int8/resolve/9077164e0d3dd1d5353743e89ceaa1d3a770838c';

/// Wählbare Modelle; das erste ist der Standard.
const asrCatalog = [parakeetV3, canary180m];

/// Entrauschen vor der Erkennung (Task_28): DPDFNet baseline (Ceva, Apache-2.0), 16 kHz, nur aus
/// dem sherpa-onnx-Release (die Dateien bei Hugging Face haben andere Hashes). Kein Erkennungsmodell.
const dpdfnetBaseline = AsrModelSpec(
  name: 'dpdfnet-baseline',
  label: 'DPDFNet (Entrauschen)',
  summary: 'Unterdrückt Hintergrundrauschen vor der Spracherkennung',
  files: [
    ModelFile(
      'dpdfnet_baseline.onnx',
      'https://github.com/k2-fsa/sherpa-onnx/releases/download/speech-enhancement-models/dpdfnet_baseline.onnx',
      8791035,
      'debaf0e8893479fca91b8b4c1eae8db195aa8980ccc9012f5809fde2b738151a',
    ),
  ],
);

// Fester Commit statt `main`: Hugging Face ersetzt Dateien dort (Parakeet-Encoder am 2026-12-14),
// dann passt der SHA-256 im Katalog nicht mehr.
const _hf =
    'https://huggingface.co/csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8/resolve/ed5d745623472f97cfc2e6c2916ee248798fc5a8';

class ModelChecksumException implements Exception {
  ModelChecksumException(this.file);
  final String file;
  @override
  String toString() => 'Prüfsumme falsch: $file';
}

class ModelManager {
  ModelManager(this.root, {HttpClient Function()? client}) : _client = client ?? HttpClient.new;
  final Directory root;
  final HttpClient Function() _client;

  Directory dirOf(AsrModelSpec s) => Directory('${root.path}/${s.name}');

  /// Fertig = alle Dateien unter endgültigem Namen mit richtiger Größe (Prüfsumme wurde beim Laden geprüft).
  Future<bool> isReady(AsrModelSpec s) async => s.files.every((f) {
    final file = File('${dirOf(s).path}/${f.name}');
    return file.existsSync() && file.lengthSync() == f.size;
  });

  /// Lädt fehlende Dateien; Netzabbrüche werden bis zu [retries]-mal wiederholt (Fortsetzen per Range).
  Future<void> ensure(
    AsrModelSpec s, {
    void Function(double)? onProgress,
    int retries = 0,
    Duration retryDelay = const Duration(seconds: 3),
  }) async {
    for (var attempt = 0; ; attempt++) {
      try {
        return await _ensureOnce(s, onProgress: onProgress);
      } on ModelChecksumException {
        rethrow;
      } on IOException {
        if (attempt >= retries) rethrow;
        await Future<void>.delayed(retryDelay * (attempt + 1));
      }
    }
  }

  /// Entfernt die Dateien eines Modells.
  Future<void> delete(AsrModelSpec s) async {
    final d = dirOf(s);
    if (d.existsSync()) await d.delete(recursive: true);
  }

  Future<void> _ensureOnce(AsrModelSpec s, {void Function(double)? onProgress}) async {
    final dir = dirOf(s)..createSync(recursive: true);
    var done = 0;
    for (final f in s.files) {
      final target = File('${dir.path}/${f.name}');
      if (target.existsSync() && target.lengthSync() == f.size) {
        done += f.size;
        onProgress?.call(done / s.totalBytes);
        continue;
      }
      final part = File('${target.path}.part');
      var have = part.existsSync() ? part.lengthSync() : 0;
      if (have > f.size) {
        part.deleteSync();
        have = 0;
      }
      if (have < f.size) {
        final c = _client();
        try {
          final req = await c.getUrl(Uri.parse(f.url));
          if (have > 0) req.headers.set(HttpHeaders.rangeHeader, 'bytes=$have-');
          final rsp = await req.close();
          if (have > 0 && rsp.statusCode != HttpStatus.partialContent) {
            have = 0; // Server ignoriert Range: von vorn
          } else if (rsp.statusCode >= 400) {
            throw HttpException('HTTP ${rsp.statusCode} für ${f.name}');
          }
          final sink = part.openWrite(mode: have > 0 ? FileMode.append : FileMode.write);
          try {
            await for (final chunk in rsp) {
              sink.add(chunk);
              have += chunk.length;
              onProgress?.call((done + have) / s.totalBytes);
            }
          } finally {
            await sink.close();
          }
        } finally {
          c.close(force: true);
        }
        if (have < f.size) throw HttpException('Download von ${f.name} abgebrochen ($have von ${f.size} B)');
      }
      final digest = await sha256.bind(part.openRead()).first;
      if (digest.toString() != f.sha256) {
        part.deleteSync();
        throw ModelChecksumException(f.name);
      }
      await part.rename(target.path);
      done += f.size;
      onProgress?.call(done / s.totalBytes);
    }
  }
}
