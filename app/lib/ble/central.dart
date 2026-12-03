/// Bluetooth-Seite der App hinter einer Schnittstelle (echte Umsetzung:
/// [UniversalBleCentral], Tests: simuliertes Gerät).
library;

import 'link.dart';

/// GATT-Layout laut docs/protocol.md, Transport BLE.
const String dictulaService = 'd1c70001-7c3e-4b9a-9a52-6469637461a1';
const String dictulaCmd = 'd1c70002-7c3e-4b9a-9a52-6469637461a1';
const String dictulaRsp = 'd1c70003-7c3e-4b9a-9a52-6469637461a1';
const int requestedMtu = 247;

class FoundDevice {
  const FoundDevice(this.id, this.name, this.rssi);
  final String id;
  final String name;
  final int rssi;
}

enum BleProblem { bluetoothOff, permissionDenied, unsupported }

class BleUnavailable implements Exception {
  const BleUnavailable(this.problem);
  final BleProblem problem;
  @override
  String toString() => 'BleUnavailable($problem)';
}

/// Gerät nicht erreichbar (advertised gerade nicht – Kurzklick öffnet 60 s).
class DeviceUnreachable implements Exception {
  const DeviceUnreachable([this.detail = '']);
  final String detail;
  @override
  String toString() => 'DeviceUnreachable $detail';
}

/// Gerät hat die Kopplung abgelehnt bzw. kennt diesen Bond nicht
/// (Pairing nur im 120-s-Fenster nach Dreifachklick).
class PairingRejected implements Exception {
  const PairingRejected([this.detail = '']);
  final String detail;
  @override
  String toString() => 'PairingRejected $detail';
}

abstract interface class DictulaCentral {
  /// Berechtigungen anfragen und Adapter prüfen; wirft [BleUnavailable].
  Future<void> ensureReady();

  /// Findet Geräte mit dem Dictula-Service bzw. Namen `Dictula-…`.
  Stream<FoundDevice> scan({Duration timeout = const Duration(seconds: 8)});

  /// Verbindet, koppelt bei [pair] (Android-Dialog „Koppeln?“), fragt MTU 247 an und
  /// abonniert RSP. Wirft [DeviceUnreachable] oder [PairingRejected].
  Future<ByteLink> connect(String id, {bool pair = false});

  /// Bond auf dem Handy entfernen.
  Future<void> forget(String id);
}
