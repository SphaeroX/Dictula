import 'dart:io';

import 'package:flutter/material.dart';
import 'package:path_provider/path_provider.dart';

import 'app.dart';
import 'ble/device_connection.dart';
import 'ble/device_registry.dart';
import 'ble/universal_ble_central.dart';
import 'storage/recording_store.dart';
import 'sync/foreground_guard.dart';
import 'sync/sync_controller.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  final central = UniversalBleCentral();
  final connection = DeviceConnection(central, DeviceRegistry());
  final docs = await getApplicationDocumentsDirectory();
  final store = RecordingStore(Directory('${docs.path}/recordings'));
  final sync = SyncController(connection, store, guard: ForegroundServiceGuard());
  runApp(DictulaApp(central: central, connection: connection, sync: sync));
}
