import 'dart:async';
import 'dart:io';

import 'package:flutter/material.dart';
import 'package:path_provider/path_provider.dart';

import 'app.dart';
import 'assistant/llama_assistant.dart';
import 'assistant/note_assistant.dart';
import 'ble/device_connection.dart';
import 'ble/device_registry.dart';
import 'ble/universal_ble_central.dart';
import 'pipeline/pipeline.dart';
import 'storage/library.dart';
import 'storage/recording_store.dart';
import 'sync/foreground_guard.dart';
import 'sync/sync_controller.dart';
import 'transcribe/asr_models.dart';
import 'transcribe/denoise_settings.dart';
import 'transcribe/device_engine.dart';
import 'transcribe/model_manager.dart';
import 'transcribe/transcription_controller.dart';
import 'upload/cloud_config.dart';
import 'upload/upload_controller.dart';
import 'wake/auto_sync.dart';
import 'wake/wake_coordinator.dart';
import 'wake/wake_source.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  final central = UniversalBleCentral();
  final connection = DeviceConnection(central, DeviceRegistry());
  final docs = await getApplicationDocumentsDirectory();
  final store = RecordingStore(Directory('${docs.path}/recordings'));
  final library = LibraryController(LibraryStore(File('${docs.path}/library.json')));
  await library.init();
  final guard = ForegroundServiceGuard();
  Future<void> busy(bool b) => b ? guard.start() : guard.stop();
  final llmModels = ModelManager(Directory('${docs.path}/models/llm'));
  final llm = AsrModels(llmModels, catalog: llmCatalog, prefsKey: 'llm_model', onBusy: busy);
  await llm.init();
  final assistantSettings = await AssistantSettings.load();
  final assistant = AssistantRunner(
    store,
    library,
    LlamaAssistant(() => '${llmModels.dirOf(llm.active).path}/model.gguf'),
    settings: assistantSettings,
    ready: () async => llm.activeReady,
    onBusy: busy,
  );
  final sync = SyncController(connection, store, guard: guard);
  final models = ModelManager(Directory('${docs.path}/models'));
  final asr = AsrModels(models, onBusy: busy);
  await asr.init();
  final denoise = DenoiseSettings(
    ready: () => models.isReady(dpdfnetBaseline),
    download: (progress) async {
      await busy(true);
      try {
        await models.ensure(dpdfnetBaseline, onProgress: progress, retries: 5);
      } finally {
        await busy(false);
      }
    },
    modelPath: '${models.dirOf(dpdfnetBaseline).path}/dpdfnet_baseline.onnx',
  );
  unawaited(denoise.load());
  final transcription = TranscriptionController(
    store,
    DeviceSpeechEngine(models, asr: asr, denoiseModel: denoise.activeModelPath),
    modelReadyCheck: () => models.isReady(asr.active),
    onBusy: (busy) => busy ? guard.start() : guard.stop(),
  );
  final upload = UploadController(
    store,
    CloudConfigStore(const KeystoreSecretStore()),
    extraFields: (r) => library.frontmatterOf(r.recId),
    holdBack: assistant.isPending,
  );
  // Task_24: Die Kette hängt am Prozess, nicht am Widget; die Engine läuft auch ohne Oberfläche,
  // wenn Android die App weckt, weil das Gerät sichtbar wurde.
  final pipeline = Pipeline(
    sync: sync,
    transcription: transcription,
    assist: () async => assistant.run(),
    upload: () async => upload.run(),
    uploadInit: upload.init,
  )..attach();
  await sync.init();
  unawaited(pipeline.start());
  final wake = ChannelWakeSource();
  final autoSync = AutoSync(wake);
  unawaited(autoSync.load());
  WakeCoordinator(
    source: wake,
    enabled: autoSync.isEnabled,
    connection: connection,
    sync: sync,
    pipeline: pipeline,
    guard: guard,
    uiVisible: uiAttached,
  ).start();
  runApp(
    DictulaApp(
      pipeline: pipeline,
      autoSync: autoSync,
      denoise: denoise,
      central: central,
      connection: connection,
      sync: sync,
      transcription: transcription,
      downloadModel: (progress) => models.ensure(asr.active, onProgress: progress, retries: 5),
      asr: asr,
      assistant: assistant,
      llm: llm,
      assistantSettings: assistantSettings,
      library: library,
      upload: upload,
    ),
  );
}
