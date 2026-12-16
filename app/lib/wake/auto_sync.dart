/// Einstellung „Automatisch synchronisieren, wenn das Gerät sichtbar wird“ (Task_24).
/// Standard aus; nur ab Android 16 verfügbar.
library;

import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'wake_source.dart';

class AutoSync extends ChangeNotifier {
  AutoSync(this.source);

  static const prefsKey = 'auto_sync';

  final WakeSource source;
  bool supported = false;
  bool enabled = false;
  bool busy = false;
  WakeEnableResult? lastResult;

  Future<void> load() async {
    supported = await source.supported();
    enabled = supported && ((await SharedPreferences.getInstance()).getBool(prefsKey) ?? false);
    notifyListeners();
  }

  /// Für die Weck-Kette: frisch aus den Einstellungen (Prozess kann neu sein).
  Future<bool> isEnabled() async {
    if (!await source.supported()) return false;
    return (await SharedPreferences.getInstance()).getBool(prefsKey) ?? false;
  }

  /// Einschalten öffnet den Systemdialog zum Zuordnen; schlägt er fehl, bleibt die Einstellung aus.
  Future<WakeEnableResult> setEnabled(bool on, {required String? deviceId}) async {
    busy = true;
    notifyListeners();
    try {
      final WakeEnableResult res;
      if (!on) {
        await source.disable();
        res = WakeEnableResult.ok;
      } else if (deviceId == null) {
        res = WakeEnableResult.notFound;
      } else {
        res = await source.enable(deviceId);
      }
      lastResult = res;
      enabled = on && res == WakeEnableResult.ok;
      await (await SharedPreferences.getInstance()).setBool(prefsKey, enabled);
      return res;
    } finally {
      busy = false;
      notifyListeners();
    }
  }

  /// Kopplung gelöscht: Zuordnung und Beobachtung mit entfernen.
  Future<void> onUnpaired() async {
    if (enabled) await setEnabled(false, deviceId: null);
  }
}
