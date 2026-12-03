/// Aufnahmen als Dateien im App-Speicher: `<name>.opus|.wav` + `<name>.json`, während des
/// Holens `<name>.part` (Frame-Strom, Fortsetzen ab Dateigröße). Gleiches Layout wie `dictula pull`.
library;

import 'dart:convert';
import 'dart:io';

import 'recording.dart';

export 'recording.dart';

class RecordingStore {
  RecordingStore(this.dir);
  final Directory dir;

  File mediaFile(Recording r) => File('${dir.path}/${r.file}');
  File partFile(String baseName) => File('${dir.path}/$baseName.part');
  File _meta(String baseName) => File('${dir.path}/$baseName.json');

  /// Alle vollständigen Aufnahmen, aufsteigend nach recId.
  Future<List<Recording>> list() async {
    if (!dir.existsSync()) return [];
    final out = <Recording>[];
    for (final f in dir.listSync().whereType<File>().where((f) => f.path.endsWith('.json'))) {
      try {
        final r = Recording.fromJson(jsonDecode(await f.readAsString()) as Map<String, dynamic>);
        if (mediaFile(r).existsSync()) out.add(r);
      } catch (_) {
        // halb geschriebene oder fremde Datei ignorieren
      }
    }
    out.sort((a, b) => a.recId.compareTo(b.recId));
    return out;
  }

  Future<Recording?> find(String baseName) async {
    final m = _meta(baseName);
    if (!m.existsSync()) return null;
    try {
      final r = Recording.fromJson(jsonDecode(await m.readAsString()) as Map<String, dynamic>);
      return mediaFile(r).existsSync() ? r : null;
    } catch (_) {
      return null;
    }
  }

  /// Schreibt Mediendatei und Metadaten atomar (erst .tmp, dann umbenennen).
  Future<void> save(Recording r, List<int> media) async {
    dir.createSync(recursive: true);
    await _atomic(mediaFile(r), (f) => f.writeAsBytes(media, flush: true));
    final text = const JsonEncoder.withIndent(' ').convert(r.toJson());
    await _atomic(_meta(r.baseName), (f) => f.writeAsString(text, flush: true));
  }

  Future<void> delete(Recording r) async {
    final md = File('${dir.path}/${r.baseName}.md');
    for (final f in [
      mediaFile(r),
      _meta(r.baseName),
      partFile(r.baseName),
      md,
      File('${dir.path}/${r.baseName}.upload.json'),
    ]) {
      if (f.existsSync()) await f.delete();
    }
  }

  File get _pendingFile => File('${dir.path}/pending_discard.json');

  /// recIds, die lokal gelöscht wurden und auf dem Gerät noch per DISCARD entfernt werden müssen.
  Future<List<int>> pendingDiscards() async {
    if (!_pendingFile.existsSync()) return [];
    try {
      return (jsonDecode(await _pendingFile.readAsString()) as List).cast<int>();
    } catch (_) {
      return [];
    }
  }

  Future<void> addPendingDiscard(int recId) async {
    final l = await pendingDiscards();
    if (!l.contains(recId)) l.add(recId);
    await _writePending(l);
  }

  Future<void> removePendingDiscard(int recId) async {
    final l = await pendingDiscards()
      ..remove(recId);
    await _writePending(l);
  }

  Future<void> _writePending(List<int> l) async {
    dir.createSync(recursive: true);
    if (l.isEmpty) {
      if (_pendingFile.existsSync()) await _pendingFile.delete();
      return;
    }
    await _atomic(_pendingFile, (f) => f.writeAsString(jsonEncode(l), flush: true));
  }

  Future<void> _atomic(File target, Future<void> Function(File) write) async {
    final tmp = File('${target.path}.tmp');
    await write(tmp);
    await tmp.rename(target.path);
  }
}
