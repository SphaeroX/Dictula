// Screen „Spracherkennung“ (Task_22): Modelle mit Größe/Status, laden, aktiv setzen, löschen.
import 'dart:io';

import 'package:dictula/transcribe/asr_models.dart';
import 'package:dictula/transcribe/model_manager.dart';
import 'package:dictula/ui/settings/speech_settings_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

void main() {
  late Directory dir;
  setUp(() {
    SharedPreferences.setMockInitialValues({});
    dir = Directory.systemTemp.createTempSync('dictula_speech_');
  });
  tearDown(() => dir.deleteSync(recursive: true));

  Future<void> settle(WidgetTester t, [int n = 8]) async {
    for (var i = 0; i < n; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 50));
    }
  }

  // Fake-Download: legt die Dateien mit richtiger Größe an (isReady prüft nur die Größe).
  Future<void> fakeDownload(AsrModelSpec s, void Function(double) p) async {
    final d = Directory('${dir.path}/${s.name}')..createSync(recursive: true);
    for (final f in s.files) {
      final raf = File('${d.path}/${f.name}').openSync(mode: FileMode.write);
      raf.truncateSync(f.size);
      raf.closeSync();
    }
    p(1);
  }

  testWidgets('Modelle anzeigen, Canary laden und verwenden, Parakeet löschen', (t) async {
    final asr = AsrModels(ModelManager(dir), download: fakeDownload);
    final changes = <String>[];
    await t.runAsync(asr.init);
    await t.runAsync(() => asr.load(parakeetV3));
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: SpeechSettingsScreen(models: asr, onChanged: () => changes.add(asr.active.name)),
      ),
    );
    await settle(t);
    expect(find.text('Parakeet TDT v3 (Standard)'), findsOneWidget);
    expect(find.text('Canary 180M Flash (klein)'), findsOneWidget);
    expect(find.textContaining('Aktiv'), findsOneWidget);
    expect(find.textContaining('197,6 MB'), findsOneWidget); // 207 169 046 B

    await t.tap(find.widgetWithText(FilledButton, 'Laden'));
    for (var i = 0; i < 50 && !asr.isReady(canary180m); i++) {
      await settle(t, 1);
    }
    await settle(t);
    expect(asr.isReady(canary180m), isTrue);
    await t.tap(find.widgetWithText(OutlinedButton, 'Verwenden'));
    await settle(t);
    expect(asr.active, same(canary180m));
    expect(changes, isNotEmpty);

    await t.tap(find.byTooltip('Modell löschen'));
    await settle(t);
    await t.tap(find.widgetWithText(FilledButton, 'Löschen'));
    for (var i = 0; i < 50 && asr.isReady(parakeetV3); i++) {
      await settle(t, 1);
    }
    expect(asr.isReady(parakeetV3), isFalse);
  });

  testWidgets('Fehler beim Laden zeigt den Grund', (t) async {
    final asr = AsrModels(ModelManager(dir), download: (s, p) async => throw const SocketException('x'));
    await t.runAsync(asr.init);
    await t.runAsync(() => asr.load(parakeetV3));
    await t.pumpWidget(MaterialApp(home: SpeechSettingsScreen(models: asr)));
    await settle(t);
    expect(find.textContaining('Keine Internetverbindung'), findsOneWidget);
  });
}
