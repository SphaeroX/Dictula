/// Weckereignis → Kette (Task_24): verbinden (bis zu 3 Versuche), Sync wie beim automatischen
/// Verbinden (Notiz bleibt offen), dann Spracherkennung, Assistent, Upload. Ohne Oberfläche
/// trennt die App danach. `done` meldet immer das Ende; Android beendet die Engine nur, wenn keine
/// Activity angehängt ist (`EngineHolder.kt`).
library;

import 'dart:async';

import '../ble/device_connection.dart';
import '../pipeline/pipeline.dart';
import '../sync/sync_controller.dart';
import 'wake_source.dart';

class WakeCoordinator {
  WakeCoordinator({
    required this.source,
    required this.enabled,
    required this.connection,
    required this.sync,
    required this.pipeline,
    required this.guard,
    required this.uiVisible,
    this.attempts = 3,
    this.retryDelay = const Duration(seconds: 10),
  });

  final WakeSource source;
  final Future<bool> Function() enabled;
  final DeviceConnection connection;
  final SyncController sync;
  final Pipeline pipeline;
  final BackgroundGuard guard;

  /// Oberfläche angehängt (Activity da): dann bleibt die Verbindung bestehen.
  final bool Function() uiVisible;
  final int attempts;
  final Duration retryDelay;

  Future<void>? _running;
  StreamSubscription<void>? _sub;

  bool get running => _running != null;

  void start() {
    _sub ??= source.events.listen((_) => handleWake());
    source.takePendingWake().then((p) {
      if (p) handleWake();
    });
  }

  void stop() {
    _sub?.cancel();
    _sub = null;
  }

  /// Ein zweites Ereignis während der Kette wartet auf dieselbe.
  Future<void> handleWake() => _running ??= _chain().whenComplete(() => _running = null);

  Future<void> _chain() async {
    if (!await enabled()) {
      await _finish(disconnect: false);
      return;
    }
    if (connection.state == LinkState.none && !await connection.loadPaired()) {
      await _finish(disconnect: false);
      return;
    }
    await guard.start(); // Foreground Service sofort: die Bindung des Systems endet bald
    try {
      await pipeline.runAfterSync(first: _connectAndSync);
    } catch (_) {
      // Sync- und Warteschlangen sind fortsetzbar; der nächste Lauf macht weiter
    } finally {
      await guard.stop();
    }
    await _finish(disconnect: true);
  }

  Future<void> _connectAndSync() async {
    final runs = sync.completedRuns;
    var ok = connection.state == LinkState.connected;
    for (var i = 0; !ok && i < attempts; i++) {
      if (i > 0 && retryDelay > Duration.zero) await Future<void>.delayed(retryDelay);
      ok = await connection.connect();
    }
    if (!ok) return;
    // connect() hat über den Listener des SyncControllers den Auto-Sync angestoßen
    if (sync.state != SyncState.syncing && sync.completedRuns == runs) {
      await sync.syncNow(closeNote: false);
    }
    await _syncIdle();
  }

  Future<void> _syncIdle() async {
    if (sync.state != SyncState.syncing) return;
    final done = Completer<void>();
    void l() {
      if (sync.state != SyncState.syncing && !done.isCompleted) done.complete();
    }

    sync.addListener(l);
    try {
      await done.future;
    } finally {
      sync.removeListener(l);
    }
  }

  Future<void> _finish({required bool disconnect}) async {
    if (disconnect && !uiVisible()) await connection.suspend();
    await source.done();
  }
}
