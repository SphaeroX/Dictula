/// Spracherkennung in der App: Modellstatus, Lauf der Warteschlange (nach jedem Sync und beim
/// Start), Status je Aufnahme für Liste und Detail.
library;

import 'package:flutter/foundation.dart';

import '../storage/recording_store.dart';
import 'transcript.dart';
import 'transcription_queue.dart';

class TranscriptionController extends ChangeNotifier {
  TranscriptionController(
    this.store,
    this.engine, {
    required this.modelReadyCheck,
    this.onBusy,
    Future<bool> Function()? mayRun,
  }) : _queue = TranscriptionQueue(store, engine, mayRun: mayRun);

  final RecordingStore store;
  final SpeechEngine engine;
  final Future<bool> Function() modelReadyCheck;

  /// Wird um jeden Lauf gerufen (Foreground Service an/aus).
  final Future<void> Function(bool busy)? onBusy;
  final TranscriptionQueue _queue;

  bool modelReady = false;
  int? current;
  final Set<int> _done = {};
  Future<int>? _running;
  bool _disposed = false;

  /// Modell-Download (0 … 1) oder null, wenn keiner läuft.
  double? downloadProgress;
  Object? downloadError;

  bool isTranscribed(int recId) => _done.contains(recId);

  Future<ParsedTranscript?> textOf(Recording r) => _queue.transcriptOf(r);

  Future<void> init() async {
    modelReady = await modelReadyCheck();
    await refresh();
  }

  Future<void> refresh() async {
    _done
      ..clear()
      ..addAll([
        for (final r in await store.list())
          if (_queue.hasTranscript(r)) r.recId,
      ]);
    _notify();
  }

  /// Arbeitet die Warteschlange ab; ein zweiter Aufruf während des Laufs wartet auf denselben
  /// (die Sperre wird gesetzt, bevor das erste `await` läuft).
  Future<int> run() async {
    final running = _running;
    if (running != null) {
      await running;
      return 0;
    }
    final f = _checkAndRun();
    _running = f;
    try {
      return await f;
    } finally {
      _running = null;
    }
  }

  Future<int> _checkAndRun() async {
    modelReady = await modelReadyCheck();
    if (!modelReady) {
      _notify();
      return 0;
    }
    return _run();
  }

  Future<int> _run() async {
    if ((await _queue.pending()).isEmpty) return 0;
    await onBusy?.call(true);
    try {
      return await _queue.runOnce(
        onChange: () {
          current = _queue.current;
          refresh();
        },
      );
    } finally {
      current = null;
      await onBusy?.call(false);
      await refresh();
    }
  }

  /// Modell laden ([download] kommt vom ModelManager) und danach die Warteschlange starten.
  Future<void> downloadModel(Future<void> Function(void Function(double) progress) download) async {
    downloadError = null;
    downloadProgress = 0;
    _notify();
    try {
      await download((p) {
        downloadProgress = p;
        _notify();
      });
      modelReady = await modelReadyCheck();
    } catch (e) {
      downloadError = e;
    } finally {
      downloadProgress = null;
      _notify();
    }
    if (modelReady) await run();
  }

  void _notify() {
    if (!_disposed) notifyListeners();
  }

  @override
  void dispose() {
    _disposed = true;
    super.dispose();
  }
}
