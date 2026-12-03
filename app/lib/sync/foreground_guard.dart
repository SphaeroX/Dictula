/// Android-Foreground-Service während des Syncs (Typ connectedDevice), damit Android die App
/// beim Wechsel in den Hintergrund nicht anhält. Nicht auf dem Host testbar.
library;

import 'package:flutter_foreground_task/flutter_foreground_task.dart';

import 'sync_controller.dart';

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

  @override
  Future<void> start() async {
    try {
      if (await FlutterForegroundTask.checkNotificationPermission() != NotificationPermission.granted) {
        await FlutterForegroundTask.requestNotificationPermission();
      }
      await FlutterForegroundTask.startService(
        serviceTypes: [ForegroundServiceTypes.connectedDevice],
        notificationTitle: 'Dictula',
        notificationText: 'Aufnahmen werden synchronisiert',
      );
    } catch (_) {
      // Ohne Service läuft der Sync trotzdem, solange die App im Vordergrund ist.
    }
  }

  @override
  Future<void> stop() async {
    try {
      await FlutterForegroundTask.stopService();
    } catch (_) {}
  }
}
