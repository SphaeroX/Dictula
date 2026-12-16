/// Einstellung „Rauschen vor dem Transkript entfernen“ (Task_28): Standard aus; Einschalten lädt
/// das Modell (DPDFNet, 8,8 MB). Ohne geladenes Modell läuft die Erkennung ohne Entrauschen.
library;

import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

class DenoiseSettings extends ChangeNotifier {
  DenoiseSettings({required this.ready, required this.download, required this.modelPath});

  static const prefsKey = 'denoise_before_asr';

  final Future<bool> Function() ready;
  final Future<void> Function(void Function(double) progress) download;
  final String modelPath;

  bool enabled = false;
  bool modelReady = false;
  double? progress;
  Object? error;

  Future<void> load() async {
    enabled = (await SharedPreferences.getInstance()).getBool(prefsKey) ?? false;
    modelReady = await ready();
    notifyListeners();
  }

  /// Pfad des Modells, wenn eingeschaltet und geladen; sonst null (Erkennung ohne Entrauschen).
  Future<String?> activeModelPath() async {
    final on = (await SharedPreferences.getInstance()).getBool(prefsKey) ?? false;
    return on && await ready() ? modelPath : null;
  }

  Future<void> setEnabled(bool on) async {
    error = null;
    if (on && !await ready()) {
      progress = 0;
      notifyListeners();
      try {
        await download((p) {
          progress = p;
          notifyListeners();
        });
      } catch (e) {
        error = e;
      } finally {
        progress = null;
      }
    }
    modelReady = await ready();
    enabled = on && modelReady;
    await (await SharedPreferences.getInstance()).setBool(prefsKey, enabled);
    notifyListeners();
  }
}
