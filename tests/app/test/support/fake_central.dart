// Fake-Bluetooth-Seite: liefert simulierte Geräte (FakeDevice) statt echter Funkverbindungen.
import 'dart:async';

import 'package:dictula/ble/central.dart';
import 'package:dictula/ble/link.dart';

import 'fake_device.dart';

class FakeCentral implements DictulaCentral {
  FakeCentral({Map<String, FakeDevice>? devices}) : devices = devices ?? {'AA:BB': FakeDevice()};

  /// Geräte in Funkreichweite (id → simuliertes Gerät).
  final Map<String, FakeDevice> devices;
  final Map<String, String> names = {'AA:BB': 'Dictula-4892'};

  /// Gerät advertised gerade (Fenster offen); sonst schlägt connect fehl.
  bool advertising = true;

  /// Pairing-Fenster am Gerät geschlossen: Gerät trennt nach der Verschlüsselung.
  bool pairingWindowOpen = true;
  BleProblem? problem;
  final Set<String> bonded = {};
  int connectCalls = 0;
  Duration scanDelay = Duration.zero;

  /// Wird gesetzt, hängt connect, bis der Completer erfüllt wird (Gerät schläft, Android-Timeout).
  Completer<void>? connectGate;

  @override
  Future<void> ensureReady() async {
    if (problem != null) throw BleUnavailable(problem!);
  }

  @override
  Stream<FoundDevice> scan({Duration timeout = const Duration(seconds: 8)}) async* {
    if (scanDelay > Duration.zero) await Future<void>.delayed(scanDelay);
    if (!advertising) return;
    for (final id in devices.keys) {
      yield FoundDevice(id, names[id] ?? 'Dictula', -60);
    }
  }

  @override
  Future<ByteLink> connect(String id, {bool pair = false}) async {
    connectCalls++;
    if (connectGate != null) await connectGate!.future;
    final d = devices[id];
    if (d == null || !advertising) throw const DeviceUnreachable();
    if (pair && !pairingWindowOpen) throw const PairingRejected();
    if (!pair && !bonded.contains(id)) throw const PairingRejected();
    if (pair) bonded.add(id);
    final fresh = d.reconnect();
    devices[id] = fresh;
    return fresh;
  }

  @override
  Future<void> forget(String id) async => bonded.remove(id);
}
