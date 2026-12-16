// Fake für das Weckereignis des Systems (Task_24, echte Fassung: ChannelWakeSource).
import 'dart:async';

import 'package:dictula/wake/wake_source.dart';

class FakeWakeSource implements WakeSource {
  final _events = StreamController<void>.broadcast();
  bool isSupported = true;
  bool pending = false;
  WakeEnableResult enableResult = WakeEnableResult.ok;
  final List<String> enabled = [];
  int disableCalls = 0;
  int doneCalls = 0;

  void fire() => _events.add(null);

  @override
  Stream<void> get events => _events.stream;
  @override
  Future<bool> supported() async => isSupported;
  @override
  Future<WakeEnableResult> enable(String deviceId) async {
    enabled.add(deviceId);
    return enableResult;
  }

  @override
  Future<void> disable() async => disableCalls++;
  @override
  Future<bool> takePendingWake() async {
    final p = pending;
    pending = false;
    return p;
  }

  @override
  Future<void> done() async => doneCalls++;
}
