/// Firmware-Update aus der App (Task_19): Datei wählen, per OTA übertragen (docs/protocol.md),
/// Neustart abwarten, neue Build-Nummer prüfen. Schlägt der Selbsttest fehl, meldet sich das Gerät
/// mit der alten Nummer zurück (Rollback).
library;

import 'dart:async';

import 'package:flutter/foundation.dart';

import '../ble/device_client.dart';
import '../ble/device_connection.dart';
import '../protocol/messages.dart';

enum FirmwareStep { idle, transferring, restarting, done, failed }

class FirmwareUpdate extends ChangeNotifier {
  FirmwareUpdate(this.connection, {required this.pick, this.reconnectTimeout = const Duration(seconds: 90)});

  final DeviceConnection connection;

  /// Datei wählen (Android: Dateiauswahl); null = abgebrochen.
  final Future<Uint8List?> Function() pick;
  final Duration reconnectTimeout;

  FirmwareStep step = FirmwareStep.idle;
  double progress = 0;
  int? before;
  int? after;
  String? message;
  DateTime? _started;
  int _bytes = 0;

  /// Übertragungsrate in KB/s (für die Anzeige).
  double get kbPerSecond {
    final s = _started;
    if (s == null) return 0;
    final ms = DateTime.now().difference(s).inMilliseconds;
    return ms == 0 ? 0 : _bytes / ms * 1000 / 1024;
  }

  void _set(FirmwareStep s, [String? msg]) {
    step = s;
    message = msg;
    notifyListeners();
  }

  Future<void> run() async {
    final file = await pick();
    if (file == null) return;
    if (file.length < 256 || file[0] != 0xE9) {
      _set(FirmwareStep.failed, 'Die Datei ist keine Dictula-Firmware (dictula.bin erwartet).');
      return;
    }
    final c = connection.client;
    if (c == null) {
      _set(FirmwareStep.failed, 'Gerät nicht verbunden. Knopf kurz drücken und erneut versuchen.');
      return;
    }
    progress = 0;
    _started = DateTime.now();
    _bytes = 0;
    _set(FirmwareStep.transferring);
    try {
      before = (await c.hello()).fw;
      await c.ota(
        file,
        onProgress: (done) {
          _bytes = done;
          progress = done / file.length;
          notifyListeners();
        },
      );
    } on DeviceError catch (e) {
      _set(
        FirmwareStep.failed,
        e.status == stCrcMismatch
            ? 'Die Übertragung war beschädigt. Die alte Firmware läuft weiter.'
            : e.status == stBusy
            ? 'Das Gerät nimmt gerade auf. Danach erneut versuchen.'
            : 'Das Gerät hat das Update abgelehnt (${e.statusName}). Die alte Firmware läuft weiter.',
      );
      return;
    } catch (_) {
      _set(FirmwareStep.failed, 'Verbindung abgebrochen. Die alte Firmware läuft weiter; erneut versuchen setzt fort.');
      return;
    }
    progress = 1;
    _set(FirmwareStep.restarting);
    final fw = await _waitForDevice();
    if (fw == null) {
      _set(FirmwareStep.failed, 'Gerät meldet sich nicht zurück. Knopf kurz drücken, dann Status prüfen.');
    } else if (fw == before) {
      after = fw;
      _set(FirmwareStep.failed, 'Neue Firmware hat den Selbsttest nicht bestanden – Gerät läuft wieder mit Build $fw.');
    } else {
      after = fw;
      _set(FirmwareStep.done);
    }
  }

  /// Wartet auf die Verbindung nach dem Neustart und liest die Build-Nummer.
  Future<int?> _waitForDevice() async {
    final deadline = DateTime.now().add(reconnectTimeout);
    // erst die Trennung durch den Neustart abwarten
    while (connection.state == LinkState.connected && DateTime.now().isBefore(deadline)) {
      await Future<void>.delayed(const Duration(milliseconds: 50));
    }
    while (DateTime.now().isBefore(deadline)) {
      if (connection.state != LinkState.connected) await connection.connect();
      final c = connection.client;
      if (c != null) {
        try {
          return (await c.hello()).fw;
        } catch (_) {}
      }
      await Future<void>.delayed(const Duration(milliseconds: 200));
    }
    return null;
  }

  void reset() => _set(FirmwareStep.idle);
}
