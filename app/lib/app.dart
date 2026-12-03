/// App-Gerüst: Theme hell/dunkel nach System, Einrichtung beim ersten Start, sonst Startscreen.
library;

import 'package:flutter/material.dart';

import 'ble/central.dart';
import 'ble/device_connection.dart';
import 'sync/sync_controller.dart';
import 'ui/home/home_screen.dart';
import 'ui/pairing/pairing_screen.dart';
import 'ui/theme/theme.dart';

class DictulaApp extends StatefulWidget {
  const DictulaApp({super.key, required this.central, required this.connection, this.sync});
  final DictulaCentral central;
  final DeviceConnection connection;

  /// Sync und Aufnahmeliste (ohne: nur Leerzustand, z. B. in Tests des App-Gerüsts).
  final SyncController? sync;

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
          ? HomeScreen(connection: widget.connection, sync: widget.sync, onPair: _openPairing)
          : const Scaffold(body: SizedBox.shrink()),
    );
  }
}
