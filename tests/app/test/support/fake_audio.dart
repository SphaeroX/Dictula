// Fake-Audio-Backend: Zeit läuft nur über advance(), Ende wird gemeldet.
import 'dart:async';

import 'package:dictula/player/audio_backend.dart';

class FakeAudioBackend implements AudioBackend {
  FakeAudioBackend({this.length = const Duration(seconds: 134)});

  final Duration length;
  final _pos = StreamController<Duration>.broadcast();
  final _done = StreamController<void>.broadcast();
  String? loaded;
  bool playing = false;
  Duration position = Duration.zero;
  bool disposed = false;
  bool failLoad = false;

  @override
  Stream<Duration> get positionStream => _pos.stream;

  @override
  Stream<void> get completedStream => _done.stream;

  @override
  Future<Duration?> load(String path) async {
    if (failLoad) throw Exception('kaputt');
    loaded = path;
    position = Duration.zero;
    return length;
  }

  @override
  Future<void> play() async => playing = true;

  @override
  Future<void> pause() async => playing = false;

  @override
  Future<void> seek(Duration to) async {
    position = to;
    _pos.add(to);
  }

  /// Wiedergabe vorspulen (nur wenn sie läuft).
  void advance(Duration d) {
    if (!playing) return;
    position += d;
    if (position >= length) {
      position = length;
      playing = false;
      _pos.add(position);
      _done.add(null);
    } else {
      _pos.add(position);
    }
  }

  @override
  Future<void> dispose() async => disposed = true;
}
