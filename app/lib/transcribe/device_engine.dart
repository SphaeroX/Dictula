/// Spracherkennung auf dem Handy: Audiodatei → 16-kHz-Samples → sherpa-onnx (eigener Isolate).
/// Opus dekodiert Android (MediaCodec, Kanal `de.dictula/opus` in MainActivity.kt); WAV (ADPCM-Aufnahmen)
/// liegt schon als 16-kHz-PCM vor. Nicht auf dem Host testbar; Logik der Teile siehe audio_prep/sherpa_engine.
library;

import 'dart:io';
import 'dart:typed_data';

import 'package:flutter/services.dart';

import 'audio_prep.dart';
import 'model_manager.dart';
import 'sherpa_engine.dart';
import 'transcription_queue.dart';

class DeviceSpeechEngine implements SpeechEngine {
  DeviceSpeechEngine(this.models, {this.spec = parakeetV3, this.numThreads = 4});

  final ModelManager models;
  final AsrModelSpec spec;
  final int numThreads;
  static const _opus = MethodChannel('de.dictula/opus');

  @override
  String get modelName => spec.name;

  @override
  Future<String> transcribe(Recording r, String path) async {
    if (!await models.isReady(spec)) throw StateError('Modell nicht geladen');
    final bytes = await File(path).readAsBytes();
    final Float32List samples;
    if (path.endsWith('.wav')) {
      samples = pcm16ToFloat(Int16List.sublistView(Uint8List.fromList(bytes.sublist(44))));
    } else {
      final ogg = readOggOpus(bytes);
      final pcm = await _opus.invokeMethod<Uint8List>('decode', {
        'head': ogg.head,
        'packets': ogg.packets,
        'preskip': ogg.preskip,
      });
      final s48 = pcm16ToFloat(Int16List.sublistView(Uint8List.fromList(pcm!)));
      samples = resample48kTo16k(s48);
    }
    return transcribeSamples(SherpaModelPaths.inDir(models.dirOf(spec).path), samples, numThreads: numThreads);
  }
}
