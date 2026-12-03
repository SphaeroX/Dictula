// Markdown mit YAML-Frontmatter (Grundlage für Upload und Claude-Routine).
import 'package:dictula/storage/recording.dart';
import 'package:dictula/transcribe/transcript.dart';
import 'package:flutter_test/flutter_test.dart';

Recording rec({int? unixS = 1796285640, String time = 'synced'}) => Recording(
  recId: 7,
  file: 'dictula_r000007.opus',
  bootId: 3,
  rtcMs: 0,
  unixS: unixS,
  time: time,
  codec: 'opus',
  frames: 6700,
  durationS: 134,
  bytes: 319488,
  crc32: 0xCBF43926,
  syncedAtMs: 0,
);

void main() {
  test('Pflichtfelder und Text', () {
    final md = buildTranscriptMarkdown(
      rec(),
      text: 'Einkaufsliste für Samstag.',
      model: 'parakeet-tdt-0.6b-v3-int8',
      start: DateTime.utc(2026, 12, 3, 8, 14),
      estimated: false,
      transcribedAt: DateTime.utc(2026, 12, 3, 8, 20),
    );
    expect(md, startsWith('---\n'));
    final head = md.split('---\n')[1];
    for (final l in [
      'id: "dictula_r000007"',
      'rec_id: 7',
      'recorded_at: "2026-12-03T08:14:00Z"',
      'time_estimated: false',
      'duration_s: 134.0',
      'audio_file: "dictula_r000007.opus"',
      'audio_crc32: "cbf43926"',
      'model: "parakeet-tdt-0.6b-v3-int8"',
      'language: "de"',
      'transcribed_at: "2026-12-03T08:20:00Z"',
    ]) {
      expect(head, contains('$l\n'));
    }
    expect(md.trimRight(), endsWith('Einkaufsliste für Samstag.'));
  });

  test('Sonderzeichen im Text und Zeit geschätzt', () {
    final md = buildTranscriptMarkdown(
      rec(unixS: null, time: 'unknown'),
      text: 'Er sagte: "Ja" --- und\n---\nweiter',
      model: 'm"x',
      start: DateTime.utc(2026, 12, 1),
      estimated: true,
      transcribedAt: DateTime.utc(2026, 12, 3),
    );
    expect(md, contains('time_estimated: true\n'));
    expect(md, contains('model: "m\\"x"\n'));
    // Frontmatter endet genau einmal mit '---' am Zeilenanfang; Text-Zeilen '---' werden entschärft
    expect('\n$md'.split('\n---\n').length, 3);
    final parsed = parseTranscriptMarkdown(md);
    expect(parsed.text, 'Er sagte: "Ja" --- und\n—\nweiter');
    expect(parsed.model, 'm"x');
  });

  test('Rechenzeit der Erkennung im Frontmatter (Echtzeitfaktor am Handy ablesbar)', () {
    final md = buildTranscriptMarkdown(
      rec(),
      text: 'x',
      model: 'm',
      start: DateTime.utc(2026),
      estimated: false,
      transcribedAt: DateTime.utc(2026),
      asrSeconds: 12.34,
    );
    expect(md, contains('asr_seconds: 12.3\n'));
    expect(md, contains('realtime_factor: 0.09\n')); // 12,34 s / 134 s
  });

  test('lesen: Text und Modell aus der Datei', () {
    final md = buildTranscriptMarkdown(
      rec(),
      text: 'Hallo Welt.',
      model: 'parakeet',
      start: DateTime.utc(2026),
      estimated: false,
      transcribedAt: DateTime.utc(2026),
    );
    final p = parseTranscriptMarkdown(md);
    expect(p.text, 'Hallo Welt.');
    expect(p.model, 'parakeet');
  });
}
