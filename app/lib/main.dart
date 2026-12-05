import 'dart:io';

import 'package:flutter/material.dart';
import 'package:path_provider/path_provider.dart';

import 'app.dart';
import 'ble/device_connection.dart';
import 'ble/device_registry.dart';
import 'ble/universal_ble_central.dart';
import 'storage/library.dart';
import 'storage/recording_store.dart';
import 'sync/foreground_guard.dart';
import 'sync/sync_controller.dart';
import 'transcribe/device_engine.dart';
import 'transcribe/model_manager.dart';
import 'transcribe/transcription_controller.dart';
import 'upload/cloud_config.dart';
import 'upload/upload_controller.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  final central = UniversalBleCentral();
  final connection = DeviceConnection(central, DeviceRegistry());
  final docs = await getApplicationDocumentsDirectory();
  final store = RecordingStore(Directory('${docs.path}/recordings'));
  final library = LibraryController(LibraryStore(File('${docs.path}/library.json')));
  final guard = ForegroundServiceGuard();
  final sync = SyncController(connection, store, guard: guard);
  final models = ModelManager(Directory('${docs.path}/models'));
  final transcription = TranscriptionController(
    store,
    DeviceSpeechEngine(models),
    modelReadyCheck: () => models.isReady(parakeetV3),
    onBusy: (busy) => busy ? guard.start() : guard.stop(),
  );
  runApp(
    DictulaApp(
      central: central,
      connection: connection,
      sync: sync,
      transcription: transcription,
      downloadModel: (progress) => models.ensure(parakeetV3, onProgress: progress),
      library: library,
      upload: UploadController(
        store,
        CloudConfigStore(const KeystoreSecretStore()),
        extraFields: (r) => library.frontmatterOf(r.recId),
      ),
    ),
  );
}
