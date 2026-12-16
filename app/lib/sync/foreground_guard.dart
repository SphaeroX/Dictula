/// Android-Foreground-Service während des Syncs (Typ connectedDevice), damit Android die App
/// beim Wechsel in den Hintergrund nicht anhält. Nicht auf dem Host testbar.
library;

import 'package:flutter/widgets.dart';
import 'package:flutter_foreground_task/flutter_foreground_task.dart';

import 'sync_controller.dart';

/// Ein Service für Sync und Spracherkennung: gezählt, läuft solange einer ihn braucht.
class ForegroundServiceGuard implements BackgroundGuard {
  ForegroundServiceGuard() {
    FlutterForegroundTask.init(
      androidNotificationOptions: AndroidNotificationOptions(
        channelId: 'dictula_sync',
        channelName: 'Synchronisierung',
        channelDescription: 'Zeigt an, solange Aufnahmen vom Gerät geholt werden.',
      ),
      iosNotificationOptions: const IOSNotificationOptions(showNotification: false),
      foregroundTaskOptions: ForegroundTaskOptions(eventAction: ForegroundTaskEventAction.nothing()),
    );
  }

  static int _users = 0;

  @override
  Future<void> start() async {
    if (_users++ > 0) return;
    try {
      // Die Abfrage braucht eine Activity; geweckt ohne Oberfläche (Task_24) startet der Service
      // trotzdem, ggf. ohne sichtbare Benachrichtigung.
      if (uiAttached() && await FlutterForegroundTask.checkNotificationPermission() != NotificationPermission.granted) {
        await FlutterForegroundTask.requestNotificationPermission();
      }
      await FlutterForegroundTask.startService(
        serviceTypes: [ForegroundServiceTypes.connectedDevice],
        notificationTitle: 'Dictula',
        notificationText: 'Aufnahmen werden synchronisiert bzw. transkribiert',
      );
    } catch (_) {
      // Ohne Service läuft der Sync trotzdem, solange die App im Vordergrund ist.
    }
  }

  @override
  Future<void> stop() async {
    if (_users == 0 || --_users > 0) return;
    try {
      await FlutterForegroundTask.stopService();
    } catch (_) {}
  }
}

/// Oberfläche angehängt (Activity da, auch im Hintergrund); ohne: Prozess wurde nur geweckt.
bool uiAttached() {
  final s = WidgetsBinding.instance.lifecycleState;
  return s != null && s != AppLifecycleState.detached;
}
