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

  Future<SyncResult> run({void Function(SyncProgress)? onProgress, void Function(List<ListEntry>)? onList}) async {
    final res = SyncResult();
    final sw = Stopwatch()..start();
    // Lokal gelöschte Aufnahmen zuerst auf dem Gerät verwerfen (Task_14)
    for (final id in await store.pendingDiscards()) {
      final st = await client.discard(id);
      if (st == stOk || st == stNotFound) await store.removePendingDiscard(id);
    }
    final skip = (await store.pendingDiscards()).toSet();
    final entries = (await client.listAll()).where((e) => !skip.contains(e.recId)).toList();
    onList?.call(entries);
    final bytesTotal = entries.fold<int>(0, (a, e) => a + e.bytes);
    var bytesDone = 0;
    void progress(int i, int? id) => onProgress?.call(
      SyncProgress(index: i, total: entries.length, bytesDone: bytesDone, bytesTotal: bytesTotal, recId: id),
    );

    progress(0, null);
    for (var i = 0; i < entries.length; i++) {
      final e = entries[i];
      final base = 'dictula_r${e.recId.toString().padLeft(6, '0')}';
      var rec = await store.find(base);
      if (rec != null && rec.bytes != e.bytes) rec = null;
      if (rec == null) {
        final part = store.partFile(base);
        store.dir.createSync(recursive: true);
        var have = part.existsSync() ? part.lengthSync() : 0;
        if (have > e.bytes) {
          part.deleteSync();
          have = 0;
        }
        bytesDone += have;
        progress(i + 1, e.recId);
        if (have < e.bytes) {
          final sink = part.openWrite(mode: FileMode.append);
          try {
            await for (final blk in client.readRange(e.recId, have, e.bytes, chunk: chunk, window: window)) {
              sink.add(blk);
              await sink.flush();
              res.bytesRead += blk.length;
              bytesDone += blk.length;
              progress(i + 1, e.recId);
            }
          } finally {
            await sink.close();
          }
        }
        final data = await part.readAsBytes();
        rec = await _export(e, data, base);
        await part.delete();
        res.pulled++;
      } else {
        bytesDone += e.bytes;
        res.skipped++;
        progress(i + 1, e.recId);
      }
      beforeCommit?.call(rec);
      final st = await client.commit(e.recId, rec.crc32);
      if (st == stOk || st == stNotFound) {
        res.committed++;
      } else {
        // CRC_MISMATCH o. ä.: lokale Kopie verwerfen, beim nächsten Sync neu holen.
        await store.delete(rec);
        res.failed++;
      }
    }
    res.elapsed = sw.elapsed;
    return res;
  }

  Future<Recording> _export(ListEntry e, Uint8List data, String base) async {
    final Uint8List media;
    final String ext;
    if (e.codec == 0) {
      ext = 'opus';
      media = buildOggOpus(
        splitFrameStream(data),
        preskip: e.preskip,
        serial: e.recId,
        tags: [
          ('DICTULA_REC_ID', '${e.recId}'),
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
      recId: e.recId,
      file: '$base.$ext',
      bootId: e.bootId,
      rtcMs: e.rtcMs,
      unixS: e.unixS == 0 ? null : e.unixS,
      time: _timeNames[e.timeFlags] ?? 'unknown',
      codec: _codecNames[e.codec] ?? '${e.codec}',
      frames: e.frames,
      durationS: (e.frames * 2) / 100,
      bytes: e.bytes,
      crc32: crc32(data),
      syncedAtMs: _now(),
    );
    await store.save(rec, media);
    return rec;
  }
}
