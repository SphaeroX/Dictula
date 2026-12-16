// Task_24: Manifest-Einträge für das Wecken über den CompanionDeviceManager.
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

void main() {
  final manifest = File('../../app/android/app/src/main/AndroidManifest.xml').readAsStringSync();

  test('Companion-Berechtigungen und uses-feature', () {
    for (final p in [
      'android.permission.REQUEST_OBSERVE_COMPANION_DEVICE_PRESENCE',
      'android.permission.REQUEST_COMPANION_START_FOREGROUND_SERVICES_FROM_BACKGROUND',
      'android.permission.REQUEST_COMPANION_RUN_IN_BACKGROUND',
    ]) {
      expect(manifest, contains('<uses-permission android:name="$p"'), reason: p);
    }
    expect(manifest, contains('android.software.companion_device_setup'));
  });

  test('Dienst mit BIND_COMPANION_DEVICE_SERVICE und Intent-Filter', () {
    final m = RegExp(r'<service[^>]*\.DictulaCompanionService"[\s\S]*?</service>').firstMatch(manifest);
    expect(m, isNotNull);
    final svc = m![0]!;
    expect(svc, contains('android.permission.BIND_COMPANION_DEVICE_SERVICE'));
    expect(svc, contains('android.companion.CompanionDeviceService'));
    expect(svc, contains('android:exported="true"'));
  });
}
