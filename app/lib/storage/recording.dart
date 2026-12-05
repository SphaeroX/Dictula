/// Eine synchronisierte Aufnahme auf dem Handy. JSON-Felder wie `dictula pull`
/// (tools/dictula_cli/pull.py), ergänzt um App-Felder.
library;

class Recording {
  Recording({
    required this.recId,
    required this.file,
    required this.bootId,
    required this.rtcMs,
    required this.unixS,
    required this.time,
    required this.codec,
    required this.frames,
    required this.durationS,
    required this.bytes,
    required this.crc32,
    required this.syncedAtMs,
    List<RecordingSegment>? segments,
  }) : segments = segments ?? [RecordingSegment(recId: recId, bytes: bytes, frames: frames, crc32: crc32)];

  factory Recording.fromJson(Map<String, dynamic> j) => Recording(
    recId: j['rec_id'] as int,
    file: j['file'] as String,
    bootId: j['boot_id'] as int,
    rtcMs: j['rtc_ms'] as int,
    unixS: j['unix_s'] as int?,
    time: j['time'] as String,
    codec: j['codec'] as String,
    frames: j['frames'] as int,
    durationS: (j['duration_s'] as num).toDouble(),
    bytes: j['bytes'] as int,
    crc32: j['crc32'] as int,
    syncedAtMs: (j['synced_at_ms'] as int?) ?? 0,
    segments: (j['segments'] as List?)?.cast<Map<String, dynamic>>().map(RecordingSegment.fromJson).toList(),
  );

  final int recId;
  final String file;
  final int bootId;
  final int rtcMs;

  /// Startzeit laut Gerät (null = unbekannt).
  final int? unixS;

  /// `synced` | `estimated` | `unknown` (Zeitbasis, docs/protocol.md).
  final String time;
  final String codec;
  final int frames;
  final double durationS;
  final int bytes;
  final int crc32;
  final int syncedAtMs;

  /// Task_26: Aufnahme-Segmente der Notiz in Reihenfolge (eine Aufnahme = ein Segment).
  final List<RecordingSegment> segments;

  String get baseName => 'dictula_r${recId.toString().padLeft(6, '0')}';

  Map<String, dynamic> toJson() => {
    'rec_id': recId,
    'file': file,
    'boot_id': bootId,
    'rtc_ms': rtcMs,
    'unix_s': unixS,
    'date_utc': unixS == null ? null : isoUtc(unixS!),
    'time': time,
    'codec': codec,
    'frames': frames,
    'duration_s': durationS,
    'bytes': bytes,
    'crc32': crc32,
    'synced_at_ms': syncedAtMs,
    'segments': [for (final s in segments) s.toJson()],
  };
}

/// Ein Segment einer Notiz, wie es auf dem Gerät liegt (COMMIT je Segment).
class RecordingSegment {
  const RecordingSegment({required this.recId, required this.bytes, required this.frames, required this.crc32});

  factory RecordingSegment.fromJson(Map<String, dynamic> j) => RecordingSegment(
    recId: j['rec_id'] as int,
    bytes: j['bytes'] as int,
    frames: j['frames'] as int,
    crc32: j['crc32'] as int,
  );

  final int recId, bytes, frames, crc32;

  Map<String, dynamic> toJson() => {'rec_id': recId, 'bytes': bytes, 'frames': frames, 'crc32': crc32};
}

/// `2026-12-03T08:00:00+00:00` wie Pythons `datetime.isoformat()`.
String isoUtc(int unixS) {
  final s = DateTime.fromMillisecondsSinceEpoch(unixS * 1000, isUtc: true).toIso8601String();
  return '${s.substring(0, 19)}+00:00';
}

/// Startzeiten für die Anzeige: bekannte Zeiten unverändert, unbekannte geschätzt.
/// Eine unbekannte Aufnahme endet spätestens beim Start der nächsten (höhere recId) mit
/// bekannter oder geschätzter Zeit; nach der letzten bekannten gilt der Sync-Zeitpunkt [nowS].
Map<int, ({int s, bool estimated})> estimateStartTimes(List<Recording> recs, {required int nowS}) {
  final sorted = [...recs]..sort((a, b) => a.recId.compareTo(b.recId));
  final out = <int, ({int s, bool estimated})>{};
  int? nextStart;
  for (final r in sorted.reversed) {
    if (r.unixS != null && r.unixS! > 0) {
      out[r.recId] = (s: r.unixS!, estimated: r.time != 'synced');
    } else {
      final end = nextStart ?? nowS;
      out[r.recId] = (s: end - r.durationS.round(), estimated: true);
    }
    nextStart = out[r.recId]!.s;
  }
  return out;
}
