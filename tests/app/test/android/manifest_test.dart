// Release-Manifest: Berechtigungen, die nur der Release-Build braucht (Debug-Manifest hat INTERNET immer).
import 'dart:io';

import 'package:flutter_test/flutter_test.dart';

void main() {
  final manifest = File('../../app/android/app/src/main/AndroidManifest.xml');

  test('Release-Manifest erlaubt Internet (Modell-Download, R2-Upload)', () {
    expect(manifest.readAsStringSync(), contains('android.permission.INTERNET'));
  });
}
