/// Transkriptions-Warteschlange: alle Aufnahmen ohne `<name>.md`, aufsteigend nach recId.
/// Zustand liegt in Dateien (Neustart setzt automatisch fort); Fehlversuche in
/// `transcribe_errors.json`, nach 3 Versuchen wird eine Aufnahme übersprungen.
library;

import 'dart:convert';
import 'dart:io';

import '../storage/recording_store.dart';
import 'transcript.dart';

export '../storage/recording_store.dart' show Recording;

abstract interface class SpeechEngine {
  String get modelName;

  /// Liefert den erkannten Text der Audiodatei [path].
  Future<String> transcribe(Recording r, String path);
}

class TranscriptionQueue {
  TranscriptionQueue(this.store, this.engine, {Future<bool> Function()? mayRun, DateTime Function()? now})
    : _mayRun = mayRun ?? (() async => true),
      _now = now ?? DateTime.now;

  static const maxAttempts = 3;

  final RecordingStore store;
  final SpeechEngine engine;
  final Future<bool> Function() _mayRun;
  final DateTime Function() _now;

  /// Gerade bearbeitete Aufnahme (für den Status „Wird transkribiert …“).
  int? current;

  File _md(Recording r) => File('${store.dir.path}/${r.baseName}.md');
  File get _errFile => File('${store.dir.path}/transcribe_errors.json');

  Future<Map<String, int>> _errors() async {
    if (!_errFile.existsSync()) return {};
    try {
      return (jsonDecode(await _errFile.readAsString()) as Map).cast<String, int>();
    } catch (_) {
      return {};
    }
  }

  Future<int> failedAttempts(int recId) async => (await _errors())['$recId'] ?? 0;

  bool hasTranscript(Recording r) => _md(r).existsSync();

  Future<ParsedTranscript?> transcriptOf(Recording r) async {
    final f = _md(r);
    if (!f.existsSync()) return null;
    try {
      return parseTranscriptMarkdown(await f.readAsString());
    } catch (_) {
      return null;
    }
  }

  Future<List<Recording>> pending() async {
    final errs = await _errors();
    return [
      for (final r in await store.list())
        if (!_md(r).existsSync() && (errs['${r.recId}'] ?? 0) < maxAttempts) r,
    ];
  }

  /// Arbeitet offene Aufnahmen ab (höchstens [limit]); liefert die Zahl der erfolgreichen.
  Future<int> runOnce({int? limit, void Function()? onChange}) async {
    var ok = 0;
    var n = 0;
    for (final r in await pending()) {
      if (limit != null && n >= limit) break;
      if (!await _mayRun()) break;
      n++;
      current = r.recId;
      onChange?.call();
      try {
        final sw = Stopwatch()..start();
        final text = await engine.transcribe(r, store.mediaFile(r).path);
        final asrSeconds = sw.elapsedMilliseconds / 1000;
        final times = estimateStartTimes(await store.list(), nowS: _now().millisecondsSinceEpoch ~/ 1000);
        final t = times[r.recId]!;
        final md = buildTranscriptMarkdown(
          r,
          text: text,
          model: engine.modelName,
          start: DateTime.fromMillisecondsSinceEpoch(t.s * 1000, isUtc: true),
          estimated: t.estimated,
          transcribedAt: _now(),
          asrSeconds: asrSeconds,
        );
        final tmp = File('${_md(r).path}.tmp');
        await tmp.writeAsString(md, flush: true);
        await tmp.rename(_md(r).path);
        ok++;
      } catch (_) {
        final errs = await _errors();
        errs['${r.recId}'] = (errs['${r.recId}'] ?? 0) + 1;
        await _errFile.writeAsString(jsonEncode(errs), flush: true);
      }
      current = null;
      onChange?.call();
    }
    return ok;
  }
}
