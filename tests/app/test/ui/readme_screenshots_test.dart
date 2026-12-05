// Rendert die App-Bilder für die README (390×844, hell, echte Roboto- und Icon-Schrift):
// Aufnahmeliste mit KI-Titeln und Ordnern, Detail mit Transkript, Spracherkennung, KI-Assistent.
// Nur mit DICTULA_README_SHOTS=<Zielordner>:
//   DICTULA_README_SHOTS=../../docs/media/app flutter test test/ui/readme_screenshots_test.dart
import 'dart:io';
import 'dart:ui' as ui;

import 'package:dictula/assistant/llama_assistant.dart';
import 'package:dictula/assistant/note_assistant.dart';
import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/player/player_controller.dart';
import 'package:dictula/storage/library.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:dictula/transcribe/asr_models.dart';
import 'package:dictula/transcribe/model_manager.dart';
import 'package:dictula/transcribe/transcript.dart';
import 'package:dictula/transcribe/transcription_controller.dart';
import 'package:dictula/transcribe/transcription_queue.dart';
import 'package:dictula/ui/detail/detail_screen.dart';
import 'package:dictula/ui/home/home_screen.dart';
import 'package:dictula/ui/settings/assistant_settings_screen.dart';
import 'package:dictula/ui/settings/speech_settings_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_audio.dart';
import '../support/fake_central.dart';

final String? outDir = Platform.environment['DICTULA_README_SHOTS'];

Future<void> loadFonts() async {
  final flutterRoot = File(Platform.resolvedExecutable).parent.parent.parent.parent.parent.parent.path;
  final dir = '$flutterRoot/bin/cache/artifacts/material_fonts';
  Future<ByteData> f(String n) async => ByteData.sublistView(await File('$dir/$n').readAsBytes());
  final roboto = FontLoader('Roboto');
  for (final n in ['roboto-regular.ttf', 'roboto-medium.ttf', 'roboto-light.ttf', 'roboto-bold.ttf']) {
    roboto.addFont(f(n));
  }
  await roboto.load();
  await (FontLoader('MaterialIcons')..addFont(f('materialicons-regular.otf'))).load();
}

class _NoEngine implements SpeechEngine {
  @override
  String get modelName => parakeetV3.name;
  @override
  Future<String> transcribe(Recording r, String path) async => '';
}

Recording rec(int id, DateTime t, double s) => Recording(
  recId: id,
  file: 'dictula_r${id.toString().padLeft(6, '0')}.opus',
  bootId: 1,
  rtcMs: 0,
  unixS: t.millisecondsSinceEpoch ~/ 1000,
  time: 'synced',
  codec: 'opus',
  frames: (s * 50).round(),
  durationS: s,
  bytes: (s * 2000).round(),
  crc32: 0,
  syncedAtMs: 0,
);

const transcriptText =
    'Idee für das Gehäuse: Die Tasterkappe etwas tiefer setzen, damit sie in der Hosentasche '
    'nicht von allein auslöst. Außerdem beim nächsten Druck helles Filament nehmen, dann scheinen '
    'die LEDs durch den Deckel. Und morgen die Akkulaufzeit im Deep Sleep noch einmal messen.';

void main() {
  setUpAll(() async {
    if (outDir != null) await loadFonts();
  });
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<void> shoot(WidgetTester t, String name) async {
    final ro = t.firstRenderObject<RenderRepaintBoundary>(find.byKey(const Key('shot')));
    final img = await t.runAsync(() async {
      final i = await ro.toImage(pixelRatio: 2);
      return i.toByteData(format: ui.ImageByteFormat.png);
    });
    Directory(outDir!).createSync(recursive: true);
    File('$outDir/$name.png').writeAsBytesSync(img!.buffer.asUint8List());
  }

  Future<void> settle(WidgetTester t, [int n = 12]) async {
    for (var i = 0; i < n; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 100));
    }
  }

  Widget frame(Widget home) => RepaintBoundary(
    key: const Key('shot'),
    child: MaterialApp(debugShowCheckedModeBanner: false, theme: DictulaTheme.light(), home: home),
  );

  // Fake-Download: Dateien mit richtiger Größe (isReady prüft nur die Größe).
  Future<void> Function(AsrModelSpec, void Function(double)) fakeDownload(Directory dir) => (s, p) async {
    final d = Directory('${dir.path}/${s.name}')..createSync(recursive: true);
    for (final f in s.files) {
      final raf = File('${d.path}/${f.name}').openSync(mode: FileMode.write);
      raf.truncateSync(f.size);
      raf.closeSync();
    }
    p(1);
  };

  testWidgets('README: Aufnahmeliste mit KI-Titeln und Ordnern', (t) async {
    t.view.physicalSize = const Size(390, 844) * 2;
    t.view.devicePixelRatio = 2;
    addTearDown(t.view.reset);
    final dir = Directory.systemTemp.createTempSync('dictula_readme_');
    addTearDown(() => dir.deleteSync(recursive: true));
    final store = RecordingStore(dir);
    final lib = LibraryController(LibraryStore(File('${dir.path}/library.json')));
    final recs = [
      (rec(1, DateTime(2026, 12, 4, 17, 40), 41), 'Werkstatt anrufen', 'Erledigen'),
      (rec(2, DateTime(2026, 12, 4, 19, 3), 212), 'Geschenkideen', 'Ideen'),
      (rec(3, DateTime(2026, 12, 5, 7, 52), 18), 'Milch, Brot, Kaffee', 'Einkauf'),
      (rec(4, DateTime(2026, 12, 5, 8, 14), 134), 'Tasterkappe tiefer', 'Ideen'),
      (rec(5, DateTime(2026, 12, 5, 9, 2), 27), null, null),
    ];
    late SyncController s;
    late TranscriptionController tr;
    await t.runAsync(() async {
      await lib.init();
      await lib.saveFolder(const Folder(name: 'Ideen', description: 'Projekte und Einfälle'));
      await lib.saveFolder(const Folder(name: 'Einkauf'));
      await lib.saveFolder(const Folder(name: 'Erledigen', instruction: 'Als Aufgabe anlegen'));
      for (final (r, title, folder) in recs) {
        await store.save(r, Uint8List(4));
        if (title == null) continue;
        final start = DateTime.fromMillisecondsSinceEpoch(r.unixS! * 1000);
        await File('${dir.path}/${r.baseName}.md').writeAsString(
          buildTranscriptMarkdown(
            r,
            text: transcriptText,
            model: parakeetV3.name,
            start: start,
            estimated: false,
            transcribedAt: start,
          ),
        );
        await lib.applySuggestion(r.recId, title: title, folder: folder);
      }
      s = SyncController(DeviceConnection(FakeCentral(), DeviceRegistry()), store);
      await s.init();
      tr = TranscriptionController(store, _NoEngine(), modelReadyCheck: () async => true);
      await tr.init();
      tr.current = 5;
    });
    await t.pumpWidget(
      frame(
        HomeScreen(
          connection: s.connection,
          sync: s,
          library: lib,
          transcription: tr,
          onPair: () {},
          onSpeech: () {},
          onAssistant: () {},
          now: () => DateTime(2026, 12, 5, 9, 30),
        ),
      ),
    );
    await settle(t);
    await shoot(t, 'app_list');
    s.dispose();
  }, skip: outDir == null);

  testWidgets('README: Detail mit Transkript', (t) async {
    t.view.physicalSize = const Size(390, 844) * 2;
    t.view.devicePixelRatio = 2;
    addTearDown(t.view.reset);
    final b = FakeAudioBackend();
    await t.pumpWidget(
      frame(
        DetailScreen(
          recording: rec(4, DateTime(2026, 12, 5, 8, 14), 134),
          path: '/x.opus',
          player: PlayerController(b),
          transcript: transcriptText,
          transcriptModel: parakeetV3.name,
          now: () => DateTime(2026, 12, 5, 9, 30),
          onShare: () async {},
          onDelete: () async {},
        ),
      ),
    );
    await t.pump();
    await t.tap(find.byTooltip('Abspielen'));
    b.advance(const Duration(seconds: 47));
    await t.pump(const Duration(milliseconds: 100));
    await shoot(t, 'app_detail');
  }, skip: outDir == null);

  testWidgets('README: Spracherkennung und KI-Assistent', (t) async {
    t.view.physicalSize = const Size(390, 844) * 2;
    t.view.devicePixelRatio = 2;
    addTearDown(t.view.reset);
    final dir = Directory.systemTemp.createTempSync('dictula_readme_models_');
    addTearDown(() => dir.deleteSync(recursive: true));
    final asr = AsrModels(ModelManager(dir), download: fakeDownload(dir));
    final llm = AsrModels(ModelManager(dir), catalog: llmCatalog, prefsKey: 'llm_model', download: fakeDownload(dir));
    late AssistantSettings settings;
    await t.runAsync(() async {
      await asr.init();
      await asr.load(parakeetV3);
      await llm.init();
      await llm.load(qwen35_2b);
      settings = await AssistantSettings.load();
    });
    await t.pumpWidget(frame(SpeechSettingsScreen(models: asr)));
    await settle(t);
    await shoot(t, 'app_speech_models');
    await t.pumpWidget(frame(AssistantSettingsScreen(models: llm, settings: settings, onRunNow: () async {})));
    await settle(t);
    await shoot(t, 'app_assistant');
  }, skip: outDir == null);
}
