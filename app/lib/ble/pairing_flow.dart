/// Ablauf der Ersteinrichtung: Geste erklären → suchen → koppeln → Uhr setzen.
/// Zustände entsprechen den abgenommenen Screens (docs/design.md, Einrichtung / Pairing).
library;

import 'dart:async';

import 'package:flutter/foundation.dart';

import 'central.dart';
import 'device_client.dart';
import 'device_connection.dart';

enum PairingStep { gesture, searching, found, pairing, done, failed }

enum PairingFailure { windowClosed, notFound, bluetoothOff, permissionDenied, other }

class PairingFlow extends ChangeNotifier {
  PairingFlow(this._central, this._connection, {this.scanTimeout = const Duration(seconds: 10)});

  final DictulaCentral _central;
  final DeviceConnection _connection;
  final Duration scanTimeout;

  PairingStep step = PairingStep.gesture;
  PairingFailure? failure;
  final List<FoundDevice> found = [];
  FoundDevice? selected;
  StreamSubscription<FoundDevice>? _scan;
  bool _disposed = false;

  void _go(PairingStep s) {
    if (_disposed) return;
    step = s;
    notifyListeners();
  }

  void _fail(PairingFailure f) {
    failure = f;
    _go(PairingStep.failed);
  }

  Future<void> search() async {
    await _scan?.cancel();
    found.clear();
    failure = null;
    selected = null;
    _go(PairingStep.searching);
    try {
      await _central.ensureReady();
    } on BleUnavailable catch (e) {
      _fail(e.problem == BleProblem.bluetoothOff ? PairingFailure.bluetoothOff : PairingFailure.permissionDenied);
      return;
    }
    final finished = Completer<void>();
    _scan = _central
        .scan(timeout: scanTimeout)
        .listen(
          (d) {
            if (found.any((f) => f.id == d.id)) return;
            found.add(d);
            if (step == PairingStep.searching) {
              _go(PairingStep.found);
            } else {
              notifyListeners();
            }
          },
          onError: (Object _) => finished.isCompleted ? null : finished.complete(),
          onDone: () => finished.isCompleted ? null : finished.complete(),
        );
    await finished.future;
    if (step == PairingStep.searching && found.isEmpty) _fail(PairingFailure.notFound);
  }

  Future<void> pair(FoundDevice d) async {
    await _scan?.cancel();
    selected = d;
    _go(PairingStep.pairing);
    try {
      final link = await _central.connect(d.id, pair: true);
      await _connection.adopt(d.id, d.name, DeviceClient(link, timeout: _connection.timeout));
      _go(PairingStep.done);
    } on PairingRejected {
      _fail(PairingFailure.windowClosed);
    } on ProtocolException {
      // Gerät trennt nach der Verschlüsselung, wenn das Pairing-Fenster zu ist.
      _fail(PairingFailure.windowClosed);
    } on DeviceUnreachable {
      _fail(PairingFailure.notFound);
    } catch (_) {
      _fail(PairingFailure.other);
    }
  }

  Future<void> cancel() async {
    await _scan?.cancel();
    _go(PairingStep.gesture);
  }

  @override
  void dispose() {
    _disposed = true;
    _scan?.cancel();
    super.dispose();
  }
}
