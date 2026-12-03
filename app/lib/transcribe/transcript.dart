/// Transkript als Markdown mit YAML-Frontmatter (`<name>.md` neben der Audiodatei).
/// Grundlage für den Upload (Task_18) und die Claude-Routine.
library;

import 'dart:convert';

import '../storage/recording.dart';

String _q(String s) => jsonEncode(s); // YAML akzeptiert JSON-Strings in doppelten Anführungszeichen

String _iso(DateTime t) => '${t.toUtc().toIso8601String().substring(0, 19)}Z';

String buildTranscriptMarkdown(
  Recording r, {
  required String text,
  required String model,
  required DateTime start,
  required bool estimated,
  required DateTime transcribedAt,
  double? asrSeconds,
}) {
  // Zeilen, die nur aus '---' bestehen, würden das Frontmatter beenden → Gedankenstrich.
  final body = text.split('\n').map((l) => l.trim() == '---' ? '—' : l).join('\n');
  return '---\n'
      'id: ${_q(r.baseName)}\n'
      'rec_id: ${r.recId}\n'
      'recorded_at: ${_q(_iso(start))}\n'
      'time_estimated: $estimated\n'
      'duration_s: ${r.durationS.toStringAsFixed(1)}\n'
      'audio_file: ${_q(r.file)}\n'
      'audio_crc32: ${_q(r.crc32.toRadixString(16).padLeft(8, '0'))}\n'
      'model: ${_q(model)}\n'
      'language: "de"\n'
      'transcribed_at: ${_q(_iso(transcribedAt))}\n'
      '${asrSeconds == null ? '' : 'asr_seconds: ${asrSeconds.toStringAsFixed(1)}\n'}'
      '${asrSeconds == null ? '' : 'realtime_factor: ${(asrSeconds / r.durationS).toStringAsFixed(2)}\n'}'
      '---\n\n'
      '$body\n';
}

class ParsedTranscript {
  ParsedTranscript(this.text, this.model);
  final String text;
  final String model;
}

ParsedTranscript parseTranscriptMarkdown(String md) {
  final lines = md.split('\n');
  if (lines.isEmpty || lines.first != '---') throw const FormatException('kein Frontmatter');
  final end = lines.indexOf('---', 1);
  if (end < 0) throw const FormatException('Frontmatter nicht beendet');
  var model = '';
  for (final l in lines.sublist(1, end)) {
    if (l.startsWith('model: ')) model = jsonDecode(l.substring(7)) as String;
  }
  final text = lines.sublist(end + 1).join('\n').trim();
  return ParsedTranscript(text, model);
}
