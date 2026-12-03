/// App-Gerüst: Theme hell/dunkel nach System, Einrichtung beim ersten Start, sonst Startscreen.
library;

import 'package:flutter/material.dart';

import 'ble/central.dart';
import 'ble/device_connection.dart';

import 'package:share_plus/share_plus.dart';

import 'player/audio_backend.dart';
import 'player/player_controller.dart';
import 'storage/recording.dart';
import 'sync/sync_controller.dart';
import 'ui/detail/detail_screen.dart';
import 'ui/home/home_screen.dart';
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
  });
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

  @override
  void initState() {
    super.initState();
    (widget.sync?.init() ?? Future<void>.value()).then((_) => widget.connection.start()).whenComplete(() {
      if (!mounted) return;
      setState(() => _started = true);
      if (widget.connection.state == LinkState.none) _openPairing();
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

  void _openDetail(Recording r) {
    final sync = widget.sync;
    if (sync == null) return;
    final path = sync.store.mediaFile(r).path;
    _nav.currentState?.push(
      MaterialPageRoute<void>(
        builder: (ctx) => DetailScreen(
          recording: r,
          path: path,
          player: PlayerController((widget.audioBackend ?? JustAudioBackend.new)()),
          onShare: () => (widget.share ?? _shareFile)(path),
          onDelete: () async {
            await sync.deleteRecording(r);
            if (ctx.mounted) Navigator.of(ctx).pop();
          },
        ),
      ),
    );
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
          ? HomeScreen(connection: widget.connection, sync: widget.sync, onPair: _openPairing, onOpen: _openDetail)
          : const Scaffold(body: SizedBox.shrink()),
    );
  }
}
