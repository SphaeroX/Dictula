// Task_24: Einstellung „Automatisch synchronisieren, wenn das Gerät sichtbar wird“.
import 'package:dictula/wake/auto_sync.dart';
import 'package:dictula/wake/wake_source.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_wake_source.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  test('Standard aus', () async {
    final a = AutoSync(FakeWakeSource());
    await a.load();
    expect(a.supported, isTrue);
    expect(a.enabled, isFalse);
    expect(await a.isEnabled(), isFalse);
  });

  test('Einschalten ordnet das Gerät zu und merkt sich die Einstellung', () async {
    final src = FakeWakeSource();
    final a = AutoSync(src);
    await a.load();
    expect(await a.setEnabled(true, deviceId: 'AA:BB'), WakeEnableResult.ok);
    expect(src.enabled, ['AA:BB']);
    expect(a.enabled, isTrue);
    final b = AutoSync(src);
    await b.load();
    expect(b.enabled, isTrue);
  });

  for (final res in [WakeEnableResult.rejected, WakeEnableResult.notFound]) {
    test('Systemdialog $res: Schalter bleibt aus', () async {
      final src = FakeWakeSource()..enableResult = res;
      final a = AutoSync(src);
      await a.load();
      expect(await a.setEnabled(true, deviceId: 'AA:BB'), res);
      expect(a.enabled, isFalse);
      expect(a.lastResult, res);
    });
  }

  test('ohne gekoppeltes Gerät lässt sich nichts einschalten', () async {
    final src = FakeWakeSource();
    final a = AutoSync(src);
    await a.load();
    expect(await a.setEnabled(true, deviceId: null), WakeEnableResult.notFound);
    expect(src.enabled, isEmpty);
    expect(a.enabled, isFalse);
  });

  test('Ausschalten und Entkoppeln heben die Beobachtung auf', () async {
    final src = FakeWakeSource();
    final a = AutoSync(src);
    await a.load();
    await a.setEnabled(true, deviceId: 'AA:BB');
    await a.setEnabled(false, deviceId: 'AA:BB');
    expect(src.disableCalls, 1);
    expect(a.enabled, isFalse);
    await a.setEnabled(true, deviceId: 'AA:BB');
    await a.onUnpaired();
    expect(src.disableCalls, 2);
    expect(a.enabled, isFalse);
  });

  test('ohne Unterstützung (älteres Android): nicht unterstützt, gilt als aus', () async {
    SharedPreferences.setMockInitialValues({AutoSync.prefsKey: true});
    final a = AutoSync(FakeWakeSource()..isSupported = false);
    await a.load();
    expect(a.supported, isFalse);
    expect(a.enabled, isFalse);
    expect(await a.isEnabled(), isFalse);
  });
}
