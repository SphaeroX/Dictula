/// Audio-Wiedergabe hinter einer Schnittstelle (echt: just_audio/ExoPlayer, Tests: Fake).
library;

import 'dart:async';

import 'package:just_audio/just_audio.dart' as ja;

abstract interface class AudioBackend {
  /// Lädt eine Datei und liefert ihre Dauer (null = unbekannt).
  Future<Duration?> load(String path);
  Future<void> play();
  Future<void> pause();
  Future<void> seek(Duration to);
  Stream<Duration> get positionStream;

  /// Meldet das Ende der Wiedergabe.
  Stream<void> get completedStream;
  Future<void> dispose();
}

/// ExoPlayer spielt Ogg Opus auf allen unterstützten Android-Versionen (eigener Ogg-Extractor).
class JustAudioBackend implements AudioBackend {
  final ja.AudioPlayer _p = ja.AudioPlayer();

  @override
  Future<Duration?> load(String path) => _p.setFilePath(path);

  @override
  Future<void> play() async {
    unawaited(_p.play()); // Future endet erst bei Pause/Ende
  }

  @override
  Future<void> pause() => _p.pause();

  @override
  Future<void> seek(Duration to) => _p.seek(to);

  @override
  Stream<Duration> get positionStream => _p.positionStream;

  @override
  Stream<void> get completedStream =>
      _p.processingStateStream.where((s) => s == ja.ProcessingState.completed).map((_) {});

  @override
  Future<void> dispose() => _p.dispose();
}
