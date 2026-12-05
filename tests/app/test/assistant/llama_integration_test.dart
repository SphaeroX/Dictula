// Echte Vorschläge mit llama.cpp (Task_23) gegen das Orakel tests/vectors/assistant/sorting.json.
// Nur mit Modell: DICTULA_LLM_MODEL=<pfad/zur/datei.gguf> flutter test test/assistant/llama_integration_test.dart
import 'dart:convert';
import 'dart:io';

import 'package:dictula/assistant/llama_assistant.dart';
import 'package:dictula/storage/library.dart';
import 'package:flutter_test/flutter_test.dart';

final String? model = Platform.environment['DICTULA_LLM_MODEL'];

void main() {
  test(
    'Ordnerwahl und Titel für die Beispieldiktate',
    () async {
      final ref = jsonDecode(File('../vectors/assistant/sorting.json').readAsStringSync()) as Map<String, dynamic>;
      final folders = [
        for (final f in ref['folders'] as List)
          Folder(name: f['name'] as String, description: f['description'] as String),
      ];
      final a = LlamaAssistant(() => model!);
      var correct = 0;
      final sw = Stopwatch()..start();
      try {
        for (final c in ref['cases'] as List) {
          final s = await a.suggest(c['text'] as String, folders);
          // ignore: avoid_print
          print('${s.folder} | ${s.title}  ← erwartet ${c['folder']}');
          expect(s.title, isNotNull);
          expect(s.title!.split(' ').length, lessThanOrEqualTo(6));
          if (s.folder == c['folder']) correct++;
        }
      } finally {
        await a.release();
      }
      // ignore: avoid_print
      print('$correct richtig, ${(sw.elapsedMilliseconds / 1000).toStringAsFixed(1)} s inkl. Laden');
      expect(correct, greaterThanOrEqualTo(ref['min_correct'] as int));
    },
    skip: model == null ? 'DICTULA_LLM_MODEL nicht gesetzt' : false,
    timeout: const Timeout(Duration(minutes: 10)),
  );
}
