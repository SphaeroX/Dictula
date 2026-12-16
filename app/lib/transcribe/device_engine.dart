/// Spracherkennung auf dem Handy: Audiodatei → 16-kHz-Samples → sherpa-onnx (eigener Isolate).
/// Opus dekodiert Android (MediaCodec, Kanal `de.dictula/opus` in MainActivity.kt); WAV (ADPCM-Aufnahmen)
/// liegt schon als 16-kHz-PCM vor. Nicht auf dem Host testbar; Logik der Teile siehe audio_prep/sherpa_engine.
library;

import 'dart:io';
import 'dart:typed_data';

import 'package:flutter/services.dart';

import 'asr_models.dart';
import 'audio_prep.dart';
import 'model_manager.dart';
import 'sherpa_engine.dart';
import 'transcription_queue.dart';

class DeviceSpeechEngine implements SpeechEngine {
  DeviceSpeechEngine(this.models, {this.asr, this.numThreads = 4, this.denoiseModel});

  /// Pfad zum Entrauschungsmodell, wenn eingeschaltet und geladen (Task_28); sonst null.
  final Future<String?> Function()? denoiseModel;

  final ModelManager models;

  /// Aktives Modell (Task_22); ohne: Parakeet v3.
  final AsrModels? asr;
  AsrModelSpec get spec => asr?.active ?? parakeetV3;
  final int numThreads;
  static const _opus = MethodChannel('de.dictula/opus');

  @override
  String get modelName => spec.name;

  @override
  Future<String> transcribe(Recording r, String path) async {
    final spec = this.spec;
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
    return transcribeWithSpec(
      spec,
      models.dirOf(spec).path,
      samples,
      numThreads: numThreads,
      denoiseModel: await denoiseModel?.call(),
    );
  }
}
