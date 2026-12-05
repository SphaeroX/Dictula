/// Holt alle Aufnahmen vom Gerät (docs/protocol.md, Ablauf wie `dictula pull`):
/// LIST → READ fortsetzbar in `.part` → Ogg Opus/WAV + JSON speichern → COMMIT.
/// COMMIT erst, wenn Datei und Metadaten auf dem Handy liegen.
library;

import 'dart:io';
import 'dart:typed_data';

import '../ble/device_client.dart';
import '../export/adpcm.dart';
import '../export/frame_stream.dart';
import '../export/ogg_opus.dart';
import '../export/wav.dart';
import '../protocol/crc32.dart';
import '../protocol/messages.dart';
import '../storage/recording_store.dart';

const _timeNames = {0: 'unknown', 1: 'estimated', 2: 'synced'};
const _codecNames = {0: 'opus', 1: 'ima-adpcm', 0xEE: 'test'};

class SyncProgress {
  const SyncProgress({
    required this.index,
    required this.total,
    required this.bytesDone,
    required this.bytesTotal,
    this.recId,
  });

  /// Nummer der aktuellen Aufnahme (1-basiert) von [total].
  final int index, total;
  final int bytesDone, bytesTotal;
  final int? recId;
}

class SyncResult {
  int pulled = 0;
  int committed = 0;
  int skipped = 0;
  int failed = 0;
  int bytesRead = 0;
  Duration elapsed = Duration.zero;

  /// Durchsatz der gelesenen Nutzdaten.
  double get kbPerSecond => elapsed.inMilliseconds == 0 ? 0 : bytesRead / elapsed.inMilliseconds * 1000 / 1024;
}

class SyncEngine {
  SyncEngine(this.client, this.store, {this.chunk = 2048, this.window = 6, int Function()? now})
    : _now = now ?? (() => DateTime.now().millisecondsSinceEpoch);

  final DeviceClient client;
  final RecordingStore store;
  final int chunk;
  final int window;
  final int Function() _now;

  /// Testhaken: läuft direkt vor dem COMMIT einer Aufnahme.
  void Function(Recording)? beforeCommit;

  /// [closeNote]: offene Notiz vorher abschließen (manueller Sync, Task_26). Der automatische
  /// Sync beim Verbinden lässt sie offen, damit weitere Segmente angehängt werden können.
  Future<SyncResult> run({
    void Function(SyncProgress)? onProgress,
    void Function(List<ListEntry>)? onList,
    bool closeNote = false,
  }) async {
    final res = SyncResult();
    final sw = Stopwatch()..start();
    if (closeNote) {
      await client.noteClose(); // BUSY/alte Firmware: Notiz bleibt offen, Sync läuft trotzdem
    }
    // Lokal gelöschte Aufnahmen zuerst auf dem Gerät verwerfen (Task_14)
    for (final id in await store.pendingDiscards()) {
      final st = await client.discard(id);
      if (st == stOk || st == stNotFound) await store.removePendingDiscard(id);
    }
    final skip = (await store.pendingDiscards()).toSet();
    final entries = (await client.listAll()).where((e) => !skip.contains(e.recId)).toList();
    onList?.call(entries);
    // Task_26: Segmente einer Notiz (gleiche noteId) werden eine Datei.
    final notes = <int, List<ListEntry>>{};
    for (final e in [...entries]..sort((a, b) => a.recId.compareTo(b.recId))) {
      notes.putIfAbsent(e.noteId, () => []).add(e);
    }
    final groups = (notes.keys.toList()..sort()).map((k) => notes[k]!).toList();
    final bytesTotal = entries.fold<int>(0, (a, e) => a + e.bytes);
    var bytesDone = 0;
    void progress(int i, int? id) => onProgress?.call(
      SyncProgress(index: i, total: groups.length, bytesDone: bytesDone, bytesTotal: bytesTotal, recId: id),
    );

    progress(0, null);
    for (var i = 0; i < groups.length; i++) {
      final segs = groups[i];
      final noteId = segs.first.noteId;
      final total = segs.fold<int>(0, (a, e) => a + e.bytes);
      final base = 'dictula_r${noteId.toString().padLeft(6, '0')}';
      var rec = await store.find(base);
      if (rec != null) {
        final known = rec.segments.map((s) => s.recId).toSet();
        final complete = rec.bytes == total || segs.every((e) => known.contains(e.recId));
        if (!complete) rec = null;
      }
      if (rec == null) {
        final part = store.partFile(base);
        store.dir.createSync(recursive: true);
        var have = part.existsSync() ? part.lengthSync() : 0;
        if (have > total) {
          part.deleteSync();
          have = 0;
        }
        bytesDone += have;
        progress(i + 1, noteId);
        final sink = part.openWrite(mode: FileMode.append);
        try {
          var start = 0;
          for (final e in segs) {
            final from = (have - start).clamp(0, e.bytes);
            if (from < e.bytes) {
              await for (final blk in client.readRange(e.recId, from, e.bytes, chunk: chunk, window: window)) {
                sink.add(blk);
                await sink.flush();
                res.bytesRead += blk.length;
                bytesDone += blk.length;
                progress(i + 1, noteId);
              }
            }
            start += e.bytes;
          }
        } finally {
          await sink.close();
        }
        final data = await part.readAsBytes();
        rec = await _export(segs, data, base);
        await part.delete();
        res.pulled++;
      } else {
        bytesDone += total;
        res.skipped++;
        progress(i + 1, noteId);
      }
      beforeCommit?.call(rec);
      final crcs = {for (final s in rec.segments) s.recId: s.crc32};
      var failed = false;
      for (final e in segs) {
        final st = await client.commit(e.recId, crcs[e.recId] ?? rec.crc32);
        if (st == stOk || st == stNotFound) {
          res.committed++;
        } else {
          failed = true;
        }
      }
      if (failed) {
        // CRC_MISMATCH o. ä.: lokale Kopie verwerfen, beim nächsten Sync neu holen.
        await store.delete(rec);
        res.failed++;
      }
    }
    res.elapsed = sw.elapsed;
    return res;
  }

  Future<Recording> _export(List<ListEntry> segs, Uint8List data, String base) async {
    final e = segs.first;
    final noteId = e.noteId;
    final frames = segs.fold<int>(0, (a, x) => a + x.frames);
    final segments = <RecordingSegment>[];
    var pos = 0;
    for (final x in segs) {
      segments.add(
        RecordingSegment(
          recId: x.recId,
          bytes: x.bytes,
          frames: x.frames,
          crc32: crc32(Uint8List.sublistView(data, pos, pos + x.bytes)),
        ),
      );
      pos += x.bytes;
    }
    final Uint8List media;
    final String ext;
    if (e.codec == 0) {
      ext = 'opus';
      media = buildOggOpus(
        splitFrameStream(data),
        preskip: e.preskip,
        serial: noteId,
        tags: [
          ('DICTULA_REC_ID', '$noteId'),
          if (segs.length > 1) ('DICTULA_SEGMENTS', segs.map((x) => x.recId).join(',')),
          ('DICTULA_BOOT_ID', '${e.bootId}'),
          if (e.unixS != 0) ('DATE', isoUtc(e.unixS)),
        ],
      );
    } else if (e.codec == 1) {
      ext = 'wav';
      media = buildWav(adpcmDecodeFrames(splitFrameStream(data)), 16000);
    } else {
      ext = 'bin';
      media = data;
    }
    final rec = Recording(
      recId: noteId,
      file: '$base.$ext',
      bootId: e.bootId,
      rtcMs: e.rtcMs,
      unixS: e.unixS == 0 ? null : e.unixS,
      time: _timeNames[e.timeFlags] ?? 'unknown',
      codec: _codecNames[e.codec] ?? '${e.codec}',
      frames: frames,
      durationS: (frames * 2) / 100,
      bytes: data.length,
      crc32: crc32(data),
      syncedAtMs: _now(),
      segments: segments,
    );
    await store.save(rec, media);
    return rec;
  }
}
