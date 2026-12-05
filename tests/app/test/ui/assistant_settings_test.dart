// Einstellungen „KI-Assistent“ (Task_23): Modellwahl wie Spracherkennung, Schalter, „Jetzt bearbeiten“.
import 'dart:io';

import 'package:dictula/assistant/llama_assistant.dart';
import 'package:dictula/assistant/note_assistant.dart';
import 'package:dictula/transcribe/asr_models.dart';
import 'package:dictula/transcribe/model_manager.dart';
import 'package:dictula/ui/settings/assistant_settings_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

void main() {
  late Directory dir;
  setUp(() {
    SharedPreferences.setMockInitialValues({});
    dir = Directory.systemTemp.createTempSync('dictula_assui_');
  });
  tearDown(() => dir.deleteSync(recursive: true));

  Future<void> settle(WidgetTester t, [int n = 8]) async {
    for (var i = 0; i < n; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 50));
    }
  }

  testWidgets('Modelle, Schalter für Titel und Sortieren, Jetzt bearbeiten', (t) async {
    final llm = AsrModels(ModelManager(dir), catalog: llmCatalog, prefsKey: 'llm_model', download: (s, p) async {});
    late AssistantSettings settings;
    await t.runAsync(() async {
      await llm.init();
      settings = await AssistantSettings.load();
    });
    var runs = 0;
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: AssistantSettingsScreen(models: llm, settings: settings, onRunNow: () async => runs++),
      ),
    );
    await settle(t);
    expect(find.text('KI-Assistent'), findsOneWidget);
    expect(find.text('Qwen3.5 2B (Standard)'), findsOneWidget);
    expect(find.text('Qwen3.5 0.8B (klein)'), findsOneWidget);
    expect(find.textContaining('1,2 GB'), findsNothing); // Größe in MB wie überall
    await t.ensureVisible(find.text('Automatisch sortieren'));
    await settle(t, 2);
    await t.tap(find.text('Automatisch sortieren'));
    await settle(t);
    expect(settings.autoSort, isFalse, reason: 'Schalter');
    final s2 = await t.runAsync(AssistantSettings.load);
    expect(s2!.autoSort, isFalse);
    expect(s2.autoTitle, isTrue);
    await t.ensureVisible(find.text('Jetzt bearbeiten'));
    await settle(t, 2);
    await t.tap(find.text('Jetzt bearbeiten'));
    await settle(t);
    expect(runs, 1);
  });
}
