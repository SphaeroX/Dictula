// Echte Spracherkennung (sherpa-onnx, Parakeet-TDT v3) auf der synthetischen Referenz
// tests/vectors/asr/diktat_tts_de.wav. Nur mit Modell (≈ 670 MB):
//   DICTULA_ASR_MODEL=<Ordner mit encoder/decoder/joiner.int8.onnx, tokens.txt> flutter test test/transcribe/sherpa_integration_test.dart
// Auf dem Host wird die Windows-DLL aus dem Paket sherpa_onnx_windows geladen.
import 'dart:convert';
import 'dart:ffi';
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/transcribe/audio_prep.dart';
import 'package:dictula/transcribe/sherpa_engine.dart';
import 'package:flutter_test/flutter_test.dart';

final String? modelDir = Platform.environment['DICTULA_ASR_MODEL'];

String? hostLibrary() {
  final cache = Platform.environment['PUB_CACHE'] ?? '${Platform.environment['LOCALAPPDATA']}/Pub/Cache';
  final hosted = Directory('$cache/hosted/pub.dev');
  if (!hosted.existsSync()) return null;
  final pkgs = hosted.listSync().whereType<Directory>().where((d) => d.path.contains('sherpa_onnx_windows-')).toList()
    ..sort((a, b) => a.path.compareTo(b.path));
  if (pkgs.isEmpty) return null;
  final dir = '${pkgs.last.path}/windows/x64';
  // Windows 11 bringt ein älteres onnxruntime.dll in System32 mit, das sonst zuerst geladen wird.
  DynamicLibrary.open('$dir/onnxruntime.dll');
  return dir;
}

Float32List readWav16k(String path) {
  final b = File(path).readAsBytesSync();
  final bd = ByteData.sublistView(b);
  expect(ascii.decode(b.sublist(0, 4)), 'RIFF');
  expect(bd.getUint32(24, Endian.little), 16000);
  var pos = 12;
  while (pos + 8 <= b.length) {
    final id = ascii.decode(b.sublist(pos, pos + 4));
    final len = bd.getUint32(pos + 4, Endian.little);
    if (id == 'data') {
      final pcm = Int16List(len ~/ 2);
      for (var i = 0; i < pcm.length; i++) {
        pcm[i] = bd.getInt16(pos + 8 + i * 2, Endian.little);
      }
      return pcm16ToFloat(pcm);
    }
    pos += 8 + len + (len & 1);
  }
  throw const FormatException('kein data-Chunk');
}

void main() {
  test(
    'Referenzdiktat enthält die erwarteten Schlüsselwörter',
    () {
      final ref = jsonDecode(File('../vectors/asr/keywords.json').readAsStringSync()) as Map<String, dynamic>;
      final samples = readWav16k('../vectors/asr/${ref['file']}');
      final sw = Stopwatch()..start();
      final text = transcribeSamplesSync(
        SherpaModelPaths.inDir(modelDir!),
        samples,
        libraryPath: hostLibrary(),
        numThreads: 4,
      );
      final secs = sw.elapsedMilliseconds / 1000;
      final audio = samples.length / 16000;
      // ignore: avoid_print
      print('Transkript: $text\nEchtzeitfaktor (PC, 4 Threads, inkl. Laden): ${(secs / audio).toStringAsFixed(2)}');
      final lower = text.toLowerCase();
      final hits = (ref['keywords'] as List).cast<String>().where(lower.contains).length;
      expect(hits, greaterThanOrEqualTo(ref['min_hits'] as int), reason: text);
    },
    skip: modelDir == null ? 'DICTULA_ASR_MODEL nicht gesetzt' : false,
    timeout: const Timeout(Duration(minutes: 5)),
  );
}
