/// Anzeigeformate (Deutsch): Dauer, Größe, Tages-Abschnitte, Uhrzeit.
library;

import 'dart:io';

import '../transcribe/model_manager.dart';

String _two(int n) => n.toString().padLeft(2, '0');

/// `2:14`, ab einer Stunde `1:02:05`.
String formatDuration(num seconds) {
  final s = seconds.round();
  final h = s ~/ 3600;
  final m = (s % 3600) ~/ 60;
  final r = s % 60;
  return h > 0 ? '$h:${_two(m)}:${_two(r)}' : '$m:${_two(r)}';
}

/// `312 KB`, `1,1 MB` (1024er-Basis wie Dateimanager).
String formatSize(int bytes) {
  if (bytes < 1024 * 1024) return '${(bytes / 1024).round()} KB';
  return '${(bytes / 1024 / 1024).toStringAsFixed(1).replaceAll('.', ',')} MB';
}

const _weekdays = ['MO.', 'DI.', 'MI.', 'DO.', 'FR.', 'SA.', 'SO.'];

/// Abschnittskopf: HEUTE, GESTERN oder `MO., 30.11.`
String dayLabel(DateTime t, DateTime now) {
  final d = DateTime(t.year, t.month, t.day);
  final today = DateTime(now.year, now.month, now.day);
  final diff = today.difference(d).inHours ~/ 24;
  if (diff == 0) return 'HEUTE';
  if (diff == 1) return 'GESTERN';
  return '${_weekdays[t.weekday - 1]}, ${_two(t.day)}.${_two(t.month)}.';
}

String formatClock(DateTime t) => '${_two(t.hour)}:${_two(t.minute)}';

/// Kurzer, verständlicher Grund für einen fehlgeschlagenen Modell-Download.
String downloadErrorText(Object e) => switch (e) {
  SocketException() => 'Keine Internetverbindung',
  ModelChecksumException() => 'Datei beschädigt, wird neu geladen',
  FileSystemException() => 'Speicher voll oder nicht beschreibbar',
  HttpException(:final message) => message,
  _ => e.toString(),
};
