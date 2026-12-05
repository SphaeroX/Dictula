// Echte Erkennung je Katalogmodell (Task_22) auf der synthetischen Referenz tests/vectors/asr/.
// Nur mit Modellordner: DICTULA_ASR_DIR_<NAME> mit NAME = Katalogname in Großbuchstaben, '-'/'.' → '_',
// z. B. DICTULA_ASR_DIR_CANARY_180M_FLASH_INT8=<Ordner>. Linux-Host: Bibliothek aus sherpa_onnx_linux.
import 'dart:convert';
import 'dart:io';

import 'package:dictula/transcribe/model_manager.dart';
import 'package:dictula/transcribe/sherpa_engine.dart';
import 'package:flutter_test/flutter_test.dart';

import 'sherpa_integration_test.dart' show readWav16k, hostLibrary;

String envName(AsrModelSpec s) => 'DICTULA_ASR_DIR_${s.name.toUpperCase().replaceAll(RegExp('[-.]'), '_')}';

String? linuxLibrary() {
  final cache = Platform.environment['PUB_CACHE'] ?? '${Platform.environment['HOME']}/.pub-cache';
  final hosted = Directory('$cache/hosted/pub.dev');
  if (!hosted.existsSync()) return null;
  final pkgs = hosted.listSync().whereType<Directory>().where((d) => d.path.contains('sherpa_onnx_linux-')).toList()
    ..sort((a, b) => a.path.compareTo(b.path));
  return pkgs.isEmpty ? null : '${pkgs.last.path}/linux/x64';
}

void main() {
  for (final spec in asrCatalog) {
    final dir = Platform.environment[envName(spec)];
    test(
      '${spec.label}: Referenzdiktat enthält die erwarteten Schlüsselwörter',
      () {
        final ref = jsonDecode(File('../vectors/asr/keywords.json').readAsStringSync()) as Map<String, dynamic>;
        final samples = readWav16k('../vectors/asr/${ref['file']}');
        final sw = Stopwatch()..start();
        final text = transcribeWithSpecSync(
          spec,
          dir!,
          samples,
          libraryPath: Platform.isLinux ? linuxLibrary() : hostLibrary(),
        );
        final rtf = sw.elapsedMilliseconds / 1000 / (samples.length / 16000);
        // ignore: avoid_print
        print('${spec.name}: $text\nEchtzeitfaktor (Host, 4 Threads, inkl. Laden): ${rtf.toStringAsFixed(2)}');
        final lower = text.toLowerCase();
        final hits = (ref['keywords'] as List).cast<String>().where(lower.contains).length;
        expect(hits, greaterThanOrEqualTo(ref['min_hits'] as int), reason: text);
      },
      skip: dir == null ? '${envName(spec)} nicht gesetzt' : false,
      timeout: const Timeout(Duration(minutes: 5)),
    );
  }
}
