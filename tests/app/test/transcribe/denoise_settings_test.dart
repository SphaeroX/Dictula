// Task_28: Einstellung „Rauschen vor dem Transkript entfernen“ (Standard aus, lädt das Modell).
import 'package:dictula/transcribe/denoise_settings.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  test('Standard aus, kein Modellpfad', () async {
    final s = DenoiseSettings(ready: () async => true, download: (_) async {}, modelPath: '/m/x.onnx');
    await s.load();
    expect(s.enabled, isFalse);
    expect(await s.activeModelPath(), isNull);
  });

  test('Einschalten lädt das Modell, danach liefert activeModelPath den Pfad', () async {
    var ready = false;
    final s = DenoiseSettings(
      ready: () async => ready,
      download: (p) async {
        p(0.5);
        ready = true;
      },
      modelPath: '/m/x.onnx',
    );
    await s.load();
    await s.setEnabled(true);
    expect(s.enabled, isTrue);
    expect(s.modelReady, isTrue);
    expect(await s.activeModelPath(), '/m/x.onnx');
    final again = DenoiseSettings(ready: () async => true, download: (_) async {}, modelPath: '/m/x.onnx');
    await again.load();
    expect(again.enabled, isTrue);
  });

  test('Download scheitert: bleibt aus, Fehler sichtbar', () async {
    final s = DenoiseSettings(
      ready: () async => false,
      download: (_) async => throw Exception('kein Netz'),
      modelPath: '/m/x.onnx',
    );
    await s.load();
    await s.setEnabled(true);
    expect(s.enabled, isFalse);
    expect(s.error, isNotNull);
    expect(await s.activeModelPath(), isNull);
  });

  test('an, aber Modell gelöscht: kein Pfad (Erkennung läuft ohne)', () async {
    SharedPreferences.setMockInitialValues({DenoiseSettings.prefsKey: true});
    final s = DenoiseSettings(ready: () async => false, download: (_) async {}, modelPath: '/m/x.onnx');
    await s.load();
    expect(await s.activeModelPath(), isNull);
  });
}
