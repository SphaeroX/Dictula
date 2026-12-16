// Task_28: Schalter „Rauschen vor dem Transkript entfernen“ im Screen „Spracherkennung“.
import 'package:dictula/transcribe/denoise_settings.dart';
import 'package:dictula/ui/settings/denoise_tile.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

const title = 'Rauschen vor dem Transkript entfernen';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<void> settle(WidgetTester t) async {
    for (var i = 0; i < 8; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 50));
    }
  }

  testWidgets('Standard aus; Einschalten lädt das Modell; Hinweis auf laute Umgebung', (t) async {
    var ready = false;
    var downloads = 0;
    final s = DenoiseSettings(
      ready: () async => ready,
      download: (p) async {
        downloads++;
        ready = true;
      },
      modelPath: '/m/x.onnx',
    );
    await t.runAsync(s.load);
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: Scaffold(body: DenoiseTile(settings: s)),
      ),
    );
    expect(find.text(title), findsOneWidget);
    expect(find.textContaining('lauter Umgebung'), findsOneWidget);
    expect(t.widget<SwitchListTile>(find.byType(SwitchListTile)).value, isFalse);
    await t.tap(find.text(title));
    await settle(t);
    expect(downloads, 1);
    expect(t.widget<SwitchListTile>(find.byType(SwitchListTile)).value, isTrue);
  });

  testWidgets('Download scheitert: Schalter aus, Fehler sichtbar', (t) async {
    final s = DenoiseSettings(
      ready: () async => false,
      download: (_) async => throw Exception('kein Netz'),
      modelPath: '/m/x.onnx',
    );
    await t.runAsync(s.load);
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: Scaffold(body: DenoiseTile(settings: s)),
      ),
    );
    await t.tap(find.text(title));
    await settle(t);
    expect(t.widget<SwitchListTile>(find.byType(SwitchListTile)).value, isFalse);
    expect(find.textContaining('Laden fehlgeschlagen'), findsOneWidget);
  });
}
