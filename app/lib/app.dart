/// App-Gerüst: Theme hell/dunkel nach System, Einrichtung beim ersten Start, sonst Startscreen.
library;

import 'dart:io';
import 'dart:typed_data';

import 'package:file_picker/file_picker.dart';
import 'package:flutter/material.dart';

import 'assistant/note_assistant.dart';
import 'ble/central.dart';
import 'ble/device_connection.dart';

import 'package:share_plus/share_plus.dart';

import 'player/audio_backend.dart';
import 'player/player_controller.dart';
import 'storage/library.dart';
import 'storage/recording.dart';
import 'sync/sync_controller.dart';
import 'transcribe/asr_models.dart';
import 'transcribe/transcription_controller.dart';
import 'settings/device_settings.dart';
import 'settings/firmware_update.dart';
import 'ui/settings/firmware_update_tile.dart';
import 'ui/settings/assistant_settings_screen.dart';
import 'ui/settings/speech_settings_screen.dart';
import 'ui/cloud/cloud_settings_screen.dart';
import 'ui/settings/device_settings_screen.dart';
import 'upload/upload_controller.dart';
import 'ui/detail/detail_screen.dart';
import 'ui/home/home_screen.dart';
import 'ui/library/folders_screen.dart';
import 'ui/pairing/pairing_screen.dart';
import 'ui/theme/theme.dart';

class DictulaApp extends StatefulWidget {
  const DictulaApp({
    super.key,
    required this.central,
    required this.connection,
    this.sync,
    this.audioBackend,
    this.share,
    this.transcription,
    this.downloadModel,
    this.upload,
    this.pickFirmware,
    this.library,
    this.shareFiles,
    this.asr,
    this.assistant,
    this.llm,
    this.assistantSettings,
  });

  /// KI-Assistent: Titel und Ordner nach der Transkription, vor dem Upload (Task_23).
  final AssistantRunner? assistant;
  final AsrModels? llm;
  final AssistantSettings? assistantSettings;

  /// Wählbare Spracherkennung (Task_22).
  final AsrModels? asr;

  /// Ordner und Titel (Task_21).
  final LibraryController? library;

  /// Teilen mehrerer Dateien (Tests); Standard: Android-Share-Sheet.
  final Future<void> Function(List<String> paths)? shareFiles;

  /// Firmware-Datei wählen (Tests); Standard: Android-Dateiauswahl.
  final Future<Uint8List?> Function()? pickFirmware;

  /// Upload nach R2 (Task_18); läuft nach jeder Transkription.
  final UploadController? upload;

  /// Spracherkennung (Task_17); läuft nach jedem Sync und beim Start.
  final TranscriptionController? transcription;

  /// Lädt das Spracherkennungsmodell (Fortschritt 0 … 1).
  final Future<void> Function(void Function(double) progress)? downloadModel;
  final DictulaCentral central;
  final DeviceConnection connection;

  /// Sync und Aufnahmeliste (ohne: nur Leerzustand, z. B. in Tests des App-Gerüsts).
  final SyncController? sync;

  /// Audio-Backend je Detail-Screen (Standard: just_audio).
  final AudioBackend Function()? audioBackend;

  /// Teilen einer Datei (Standard: Android-Share-Sheet).
  final Future<void> Function(String path)? share;

  @override
  State<DictulaApp> createState() => _DictulaAppState();
}

class _DictulaAppState extends State<DictulaApp> {
  final _nav = GlobalKey<NavigatorState>();
  bool _started = false;
  int _syncRuns = 0;

  void _afterSync() {
    final s = widget.sync!;
    if (s.completedRuns != _syncRuns) {
      _syncRuns = s.completedRuns;
      widget.transcription?.run();
    }
  }

  @override
  void initState() {
    super.initState();
    widget.sync?.addListener(_afterSync);
    final tr = widget.transcription;
    final up = widget.upload;
    if (tr != null) tr.addListener(_afterTranscription);
    widget.library?.init();
    widget.asr?.init();
    _startPipeline(tr, up);
    // Startscreen erscheint, sobald Liste und gekoppeltes Gerät geladen sind; der
    // Verbindungsversuch läuft im Hintergrund (Gerät schläft meist, Timeout dauert).
    (widget.sync?.init() ?? Future<void>.value()).then((_) => widget.connection.loadPaired()).whenComplete(() {
      if (!mounted) return;
      setState(() => _started = true);
      if (widget.connection.state == LinkState.none) {
        _openPairing();
      } else {
        widget.connection.connect();
      }
    });
  }

  void _openPairing() {
    _nav.currentState?.push(
      MaterialPageRoute<void>(
        fullscreenDialog: true,
        builder: (ctx) => PairingScreen(
          central: widget.central,
          connection: widget.connection,
          onDone: () => Navigator.of(ctx).pop(),
        ),
      ),
    );
  }

  /// Beim Start: Stand laden, offene Erkennungen abarbeiten, dann offene Uploads.
  Future<void> _startPipeline(TranscriptionController? tr, UploadController? up) async {
    await up?.init();
    if (tr != null) {
      await tr.init();
      await tr.run();
    }
    await widget.assistant?.run();
    await up?.run();
  }

  int? _lastTranscribing;

  /// Nach jeder fertigen Erkennung hochladen; mit KI-Assistent erst, wenn die Warteschlange leer
  /// ist (Spracherkennung und Sprachmodell nicht gleichzeitig im Speicher), dann Assistent → Upload.
  void _afterTranscription() {
    final now = widget.transcription!.current;
    if (_lastTranscribing != null && now != _lastTranscribing) {
      if (widget.assistant == null) {
        widget.upload?.run();
      } else if (now == null) {
        _assistThenUpload();
      }
    }
    _lastTranscribing = now;
  }

  Future<void> _assistThenUpload() async {
    await widget.assistant?.run();
    await widget.upload?.run();
  }

  void _openAssistant() {
    final llm = widget.llm;
    final settings = widget.assistantSettings;
    if (llm == null || settings == null) return;
    _nav.currentState?.push(
      MaterialPageRoute<void>(
        builder: (ctx) => AssistantSettingsScreen(models: llm, settings: settings, onRunNow: _assistThenUpload),
      ),
    );
  }

  void _openDevice() {
    _nav.currentState?.push(
      MaterialPageRoute<void>(
        builder: (ctx) => DeviceSettingsScreen(
          settings: DeviceSettings(widget.connection),
          firmwareUpdate: FirmwareUpdateTile(
            update: FirmwareUpdate(widget.connection, pick: widget.pickFirmware ?? _pickFirmware),
          ),
          onUnpaired: () {
            Navigator.of(ctx).popUntil((r) => r.isFirst);
            _openPairing();
          },
        ),
      ),
    );
  }

  /// Android-Dateiauswahl für dictula.bin.
  static Future<Uint8List?> _pickFirmware() async {
    final files = await FilePicker.pickFiles(dialogTitle: 'Firmware wählen (dictula.bin)');
    final path = files.isEmpty ? null : files.first.path;
    return path == null ? null : File(path).readAsBytes();
  }

  void _openCloud() {
    final up = widget.upload;
    if (up == null) return;
    _nav.currentState?.push(
      MaterialPageRoute<void>(
        builder: (ctx) => CloudSettingsScreen(
          initial: up.config,
          onSave: (c) async {
            await up.saveConfig(c);
            await up.run();
          },
        ),
      ),
    );
  }

  @override
  void dispose() {
    widget.transcription?.removeListener(_afterTranscription);
    widget.sync?.removeListener(_afterSync);
    super.dispose();
  }

  Future<void> _openDetail(Recording r) async {
    final sync = widget.sync;
    if (sync == null) return;
    final path = sync.store.mediaFile(r).path;
    final tr = widget.transcription;
    final text = await tr?.textOf(r);
    _nav.currentState?.push(
      MaterialPageRoute<void>(
        builder: (ctx) => DetailScreen(
          recording: r,
          path: path,
          transcript: text?.text,
          transcriptModel: text?.model,
          transcribing: tr?.current == r.recId,
          uploaded: widget.upload?.isUploaded(r.recId) ?? false,
          onReupload: widget.upload?.configured ?? false ? () => widget.upload!.reupload(r) : null,
          player: PlayerController((widget.audioBackend ?? JustAudioBackend.new)()),
          onShare: () => (widget.share ?? _shareFile)(path),
          onDelete: () async {
            await sync.deleteRecording(r);
            await widget.library?.forget([r.recId]);
            if (ctx.mounted) Navigator.of(ctx).pop();
          },
        ),
      ),
    );
  }

  /// Mehrere Aufnahmen teilen: Audio und, falls vorhanden, Transkript.
  Future<void> _shareMany(List<Recording> rs) async {
    final sync = widget.sync;
    if (sync == null || rs.isEmpty) return;
    final paths = <String>[
      for (final r in rs) ...[
        sync.store.mediaFile(r).path,
        if (File('${sync.store.dir.path}/${r.baseName}.md').existsSync()) '${sync.store.dir.path}/${r.baseName}.md',
      ],
    ];
    await (widget.shareFiles ?? _sharePaths)(paths);
  }

  static Future<void> _sharePaths(List<String> paths) async {
    await SharePlus.instance.share(ShareParams(files: [for (final p in paths) XFile(p)]));
  }

  /// Bereits hochgeladene Aufnahmen gehen erneut an Claude, wenn der Zielordner eine Anweisung hat.
  Future<void> _afterMove(List<Recording> rs, Folder? f) async {
    final up = widget.upload;
    if (up == null || f == null || f.instruction.isEmpty) return;
    for (final r in rs) {
      if (up.isUploaded(r.recId)) await up.resend(r);
    }
  }

  void _openSpeech() {
    final asr = widget.asr;
    if (asr == null) return;
    _nav.currentState?.push(
      MaterialPageRoute<void>(
        builder: (ctx) => SpeechSettingsScreen(
          models: asr,
          onChanged: () async {
            final tr = widget.transcription;
            if (tr == null) return;
            await tr.init();
            await tr.run();
          },
        ),
      ),
    );
  }

  void _openFolders() {
    final lib = widget.library;
    if (lib == null) return;
    _nav.currentState?.push(MaterialPageRoute<void>(builder: (ctx) => FoldersScreen(library: lib)));
  }

  static Future<void> _shareFile(String path) async {
    await SharePlus.instance.share(ShareParams(files: [XFile(path, mimeType: 'audio/ogg')]));
  }

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Dictula',
      navigatorKey: _nav,
      debugShowCheckedModeBanner: false,
      theme: DictulaTheme.light(),
      darkTheme: DictulaTheme.dark(),
      themeMode: ThemeMode.system,
      home: _started
          ? HomeScreen(
              connection: widget.connection,
              sync: widget.sync,
              transcription: widget.transcription,
              upload: widget.upload,
              onCloud: widget.upload != null ? _openCloud : null,
              onDevice: _openDevice,
              onPair: _openPairing,
              onOpen: _openDetail,
              library: widget.library,
              onShare: _shareMany,
              onFolders: widget.library != null ? _openFolders : null,
              onMoved: _afterMove,
              onSpeech: widget.asr != null ? _openSpeech : null,
              onAssistant: widget.llm != null && widget.assistantSettings != null ? _openAssistant : null,
              onDownloadModel: widget.transcription != null && widget.downloadModel != null
                  ? () => widget.transcription!.downloadModel(widget.downloadModel!)
                  : null,
            )
          : const Scaffold(body: SizedBox.shrink()),
    );
  }
}
