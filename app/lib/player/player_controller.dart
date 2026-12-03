/// Zustand des Players für den Detail-Screen (Play/Pause, Seek, ±10 s, Ende).
library;

import 'dart:async';

import 'package:flutter/foundation.dart';

import 'audio_backend.dart';

enum PlayerState { idle, loading, paused, playing, completed, error }

class PlayerController extends ChangeNotifier {
  PlayerController(this._backend);

  final AudioBackend _backend;
  PlayerState state = PlayerState.idle;
  Duration position = Duration.zero;
  Duration duration = Duration.zero;
  final List<StreamSubscription<Object?>> _subs = [];
  bool _disposed = false;

  void _set(PlayerState s) {
    state = s;
    _notify();
  }

  void _notify() {
    if (!_disposed) notifyListeners();
  }

  Future<void> open(String path) async {
    _set(PlayerState.loading);
    try {
      duration = await _backend.load(path) ?? Duration.zero;
    } catch (_) {
      _set(PlayerState.error);
      return;
    }
    position = Duration.zero;
    _subs
      ..add(
        _backend.positionStream.listen((p) {
          position = p > duration && duration > Duration.zero ? duration : p;
          _notify();
        }),
      )
      ..add(
        _backend.completedStream.listen((_) async {
          await _backend.pause();
          position = duration;
          _set(PlayerState.completed);
        }),
      );
    _set(PlayerState.paused);
  }

  Future<void> toggle() async {
    switch (state) {
      case PlayerState.playing:
        await _backend.pause();
        _set(PlayerState.paused);
      case PlayerState.paused:
        await _backend.play();
        _set(PlayerState.playing);
      case PlayerState.completed:
        await seek(Duration.zero);
        await _backend.play();
        _set(PlayerState.playing);
      default:
        return;
    }
  }

  Future<void> seek(Duration to) async {
    final d = to < Duration.zero ? Duration.zero : (to > duration ? duration : to);
    await _backend.seek(d);
    position = d;
    if (state == PlayerState.completed && d < duration) state = PlayerState.paused;
    _notify();
  }

  Future<void> skip(Duration by) => seek(position + by);

  @override
  void dispose() {
    _disposed = true;
    for (final s in _subs) {
      s.cancel();
    }
    _backend.dispose();
    super.dispose();
  }
}
