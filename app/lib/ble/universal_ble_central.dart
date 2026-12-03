/// Echte Bluetooth-Anbindung über `universal_ble` (BSD-3, Begründung in docs/architecture.md).
/// Nicht auf dem Host testbar; Verhalten am Handy geprüft (Task_12, Notizen).
library;

import 'dart:async';
import 'dart:typed_data';

import 'package:universal_ble/universal_ble.dart';

import 'central.dart';
import 'link.dart';

class UniversalBleCentral implements DictulaCentral {
  static const _connectTimeout = Duration(seconds: 12);

  @override
  Future<void> ensureReady() async {
    if (!await UniversalBle.hasPermissions()) {
      await UniversalBle.requestPermissions();
      if (!await UniversalBle.hasPermissions()) {
        throw const BleUnavailable(BleProblem.permissionDenied);
      }
    }
    final s = await UniversalBle.getBluetoothAvailabilityState();
    switch (s) {
      case AvailabilityState.poweredOn:
        return;
      case AvailabilityState.unsupported:
        throw const BleUnavailable(BleProblem.unsupported);
      case AvailabilityState.unauthorized:
        throw const BleUnavailable(BleProblem.permissionDenied);
      default:
        throw const BleUnavailable(BleProblem.bluetoothOff);
    }
  }

  static bool _isDictula(BleDevice d) => d.services.contains(dictulaService) || (d.name ?? '').startsWith('Dictula');

  @override
  Stream<FoundDevice> scan({Duration timeout = const Duration(seconds: 8)}) {
    late StreamController<FoundDevice> out;
    StreamSubscription<BleDevice>? sub;
    Timer? timer;
    Future<void> stop() async {
      timer?.cancel();
      await sub?.cancel();
      try {
        await UniversalBle.stopScan();
      } catch (_) {}
      if (!out.isClosed) await out.close();
    }

    out = StreamController<FoundDevice>(
      onListen: () async {
        sub = UniversalBle.scanStream.listen((d) {
          if (_isDictula(d) && !out.isClosed) {
            out.add(FoundDevice(d.deviceId, d.name ?? 'Dictula', d.rssi ?? -100));
          }
        });
        timer = Timer(timeout, stop);
        try {
          await UniversalBle.startScan();
        } catch (e) {
          if (!out.isClosed) out.addError(e);
          await stop();
        }
      },
      onCancel: stop,
    );
    return out.stream;
  }

  @override
  Future<ByteLink> connect(String id, {bool pair = false}) async {
    try {
      await UniversalBle.connect(id, timeout: _connectTimeout);
    } catch (e) {
      throw DeviceUnreachable('$e');
    }
    try {
      if (pair && (await UniversalBle.isPaired(id) != true)) {
        await UniversalBle.pair(id, timeout: const Duration(seconds: 60));
      }
      await UniversalBle.discoverServices(id);
      var mtu = 23;
      try {
        mtu = await UniversalBle.requestMtu(id, requestedMtu);
      } catch (_) {}
      try {
        await UniversalBle.requestConnectionPriority(id, BleConnectionPriority.highPerformance);
      } catch (_) {}
      final link = _UniversalBleLink(id, mtu - 3);
      await UniversalBle.subscribeNotifications(id, dictulaService, dictulaRsp);
      return link;
    } catch (e) {
      try {
        await UniversalBle.disconnect(id);
      } catch (_) {}
      // Gerät trennt nach der Verschlüsselung, wenn es den Peer nicht koppeln will.
      throw PairingRejected('$e');
    }
  }

  @override
  Future<void> forget(String id) async {
    try {
      await UniversalBle.disconnect(id);
    } catch (_) {}
    try {
      await UniversalBle.unpair(id);
    } catch (_) {}
  }
}

class _UniversalBleLink implements ByteLink {
  _UniversalBleLink(this.id, this.maxWrite) {
    _values = UniversalBle.characteristicValueStream(id, dictulaRsp).listen((v) {
      if (!_in.isClosed) _in.add(v);
    });
    _conn = UniversalBle.connectionStream(id).listen((connected) {
      if (!connected) _finish();
    });
  }

  final String id;
  @override
  final int maxWrite;
  final _in = StreamController<Uint8List>.broadcast();
  late final StreamSubscription<Uint8List> _values;
  late final StreamSubscription<bool> _conn;

  void _finish() {
    _values.cancel();
    _conn.cancel();
    if (!_in.isClosed) _in.close();
  }

  @override
  Stream<Uint8List> get incoming => _in.stream;

  @override
  Future<void> write(Uint8List data) => UniversalBle.write(id, dictulaService, dictulaCmd, data, withoutResponse: true);

  @override
  Future<void> close() async {
    _finish();
    try {
      await UniversalBle.disconnect(id);
    } catch (_) {}
  }
}
