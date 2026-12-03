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

class AsrModelSpec {
  const AsrModelSpec({required this.name, required this.files});
  final String name;
  final List<ModelFile> files;
  int get totalBytes => files.fold(0, (a, f) => a + f.size);
}

/// Standardmodell (freigegeben in Task_17): NVIDIA Parakeet-TDT-0.6b-v3, int8, für sherpa-onnx.
/// Lizenz CC-BY-4.0 (NVIDIA); Quelle: Hugging Face csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8.
const parakeetV3 = AsrModelSpec(
  name: 'parakeet-tdt-0.6b-v3-int8',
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
const _hf = 'https://huggingface.co/csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8/resolve/main';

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

  Future<void> ensure(AsrModelSpec s, {void Function(double)? onProgress}) async {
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
