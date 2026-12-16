/// Steuert den Sync in der App: automatisch bei jeder neuen Verbindung, manuell über
/// „Synchronisieren“. Hält die Liste der Aufnahmen auf dem Handy für die Oberfläche.
library;

import 'dart:async';

import 'package:flutter/foundation.dart';

import '../ble/device_connection.dart';
import '../storage/recording_store.dart';
import '../protocol/messages.dart';
import 'sync_engine.dart';

export 'sync_engine.dart' show SyncProgress, SyncResult;

enum SyncState { idle, syncing, unreachable, failed }

/// Hält die App während des Syncs am Leben (Android: Foreground Service).
abstract interface class BackgroundGuard {
  Future<void> start();
  Future<void> stop();
}

class NoBackgroundGuard implements BackgroundGuard {
  const NoBackgroundGuard();
  @override
  Future<void> start() async {}
  @override
  Future<void> stop() async {}
}

/// Speicherstand des Geräts für die Speicherzeile.
class DeviceStorage {
  const DeviceStorage({required this.usedPercent, required this.freeMinutes});

  /// Opus 16 kbit/s + 2 B Längenfeld je 20-ms-Frame (docs/flash-format.md).
  static const int bytesPerSecond = 2100;
  static const int sectorBytes = 4096;

  /// Task_36: Hardware V2 zählt in 64-KB-Segmenten (Flash-Format 3, docs/protocol.md).
  static const int segmentBytes = 65536;

  /// Frame-Strom je Sekunde: Opus-Bitrate plus 2 B Längenfeld je 20-ms-Frame.
  static int bytesPerSecondFor(int kbps) => kbps * 125 + 100;

  /// Speicherstand aus STATUS; [hw] aus HELLO, [opusKbps] aus CONFIG-Schlüssel 7 (null = Standard).
  factory DeviceStorage.fromStatus(DeviceStatus s, {int hw = Hello.hwV1, int? opusKbps}) {
    final v2 = hw == Hello.hwV2;
    final unit = v2 ? segmentBytes : sectorBytes;
    final rate = bytesPerSecondFor(opusKbps ?? (v2 ? 24 : 16));
    return DeviceStorage(
      usedPercent: s.sectorsTotal == 0 ? 0 : (s.sectorsUsed * 100 / s.sectorsTotal).round(),
      freeMinutes: s.sectorsFree * unit ~/ rate ~/ 60,
    );
  }

  final int usedPercent;
  final int freeMinutes;
}

class SyncController extends ChangeNotifier {
  SyncController(this.connection, this.store, {this.guard = const NoBackgroundGuard()});

  final DeviceConnection connection;
  final RecordingStore store;
  final BackgroundGuard guard;

  List<Recording> recordings = [];
  SyncState state = SyncState.idle;
  SyncProgress? progress;

  /// Aufnahmen, die beim letzten LIST noch auf dem Gerät lagen (für „Auf dem Gerät“/„Wird geholt“).
  List<ListEntry> deviceEntries = [];
  DateTime? syncStarted;
  SyncResult? lastResult;
  Object? lastError;

  /// Zählt abgeschlossene Läufe (für die Snackbar „N Aufnahmen synchronisiert“).
  int completedRuns = 0;

  LinkState _lastLink = LinkState.none;
  bool _disposed = false;

  DeviceStorage? get deviceStorage {
    final s = connection.status;
    if (s == null || s.sectorsTotal == 0) return null;
    return DeviceStorage.fromStatus(s, hw: connection.hello?.hw ?? Hello.hwV1);
  }

  Future<void> init() async {
    recordings = await store.list();
    _lastLink = connection.state;
    connection.addListener(_onConnection);
    _notify();
  }

  void _onConnection() {
    final now = connection.state;
    final becameConnected = now == LinkState.connected && _lastLink != LinkState.connected;
    _lastLink = now;
    if (becameConnected) {
      unawaited(syncNow(closeNote: false));
    } else {
      _notify();
    }
  }

  /// Manuell („Synchronisieren“) schließt die offene Notiz ab (Task_26); der Auto-Sync beim
  /// Verbinden nicht.
  Future<void> syncNow({bool closeNote = true}) async {
    if (state == SyncState.syncing) return;
    if (connection.state != LinkState.connected) {
      state = SyncState.syncing;
      _notify();
      final ok = await connection.connect();
      if (!ok) {
        state = SyncState.unreachable;
        _notify();
        return;
      }
      // connect() hat über den Listener bereits einen Lauf angestoßen, falls nötig
      if (state != SyncState.syncing) return;
    }
    final client = connection.client;
    if (client == null) {
      state = SyncState.unreachable;
      _notify();
      return;
    }
    state = SyncState.syncing;
    progress = null;
    syncStarted = DateTime.now();
    _notify();
    await guard.start();
    try {
      final res = await SyncEngine(client, store).run(
        closeNote: closeNote,
        onProgress: (p) {
          progress = p;
          _notify();
        },
        onList: (e) {
          deviceEntries = e;
          _notify();
        },
      );
      try {
        await connection.refreshStatus();
      } catch (_) {}
      recordings = await store.list();
      deviceEntries = [];
      lastResult = res;
      lastError = null;
      completedRuns++;
      state = SyncState.idle;
    } catch (e) {
      recordings = await store.list();
      lastError = e;
      state = SyncState.failed;
    } finally {
      await guard.stop();
      progress = null;
      _notify();
    }
  }

  /// Löscht lokal und auf dem Gerät (DISCARD; ohne Verbindung vorgemerkt bis zum nächsten Sync).
  Future<void> deleteRecording(Recording r) async {
    await store.addPendingDiscard(r.recId);
    await store.delete(r);
    recordings = await store.list();
    _notify();
    final c = connection.client;
    if (c != null && state != SyncState.syncing) {
      try {
        final st = await c.discard(r.recId);
        if (st == stOk || st == stNotFound) await store.removePendingDiscard(r.recId);
      } catch (_) {
        // bleibt vorgemerkt
      }
    }
  }

  /// Für die Einstellungen: „2 Aufnahmen · 1,2 MB · 48,3 KB/s“ (Durchsatz am Handy ablesbar).
  String? get lastSyncSummary {
    final r = lastResult;
    if (r == null) return null;
    final mb = (r.bytesRead / 1024 / 1024).toStringAsFixed(1).replaceAll('.', ',');
    final kbs = r.kbPerSecond.toStringAsFixed(1).replaceAll('.', ',');
    return '${r.pulled} ${r.pulled == 1 ? 'Aufnahme' : 'Aufnahmen'} · $mb MB · $kbs KB/s';
  }

  Future<void> reload() async {
    recordings = await store.list();
    _notify();
  }

  void _notify() {
    if (!_disposed) notifyListeners();
  }

  @override
  void dispose() {
    _disposed = true;
    connection.removeListener(_onConnection);
    super.dispose();
  }
}
