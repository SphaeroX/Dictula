/// Weckereignis des Systems: Android meldet, dass das gekoppelte Gerät sichtbar wurde
/// (CompanionDeviceManager, Task_24, docs/research/Task_24-hintergrund-sync.md).
/// Kanal `de.dictula/wake`, Gegenstück in `EngineHolder.kt`.
library;

import 'dart:async';

import 'package:flutter/services.dart';

enum WakeEnableResult { ok, rejected, notFound, unsupported }

abstract interface class WakeSource {
  /// Je Sichtbarkeitsfenster des Geräts ein Ereignis.
  Stream<void> get events;

  /// Android 16 oder neuer (Beobachtung über `ObservingDevicePresenceRequest`).
  Future<bool> supported();

  /// Gerät zuordnen (Systemdialog) und beobachten.
  Future<WakeEnableResult> enable(String deviceId);
  Future<void> disable();

  /// Ereignis, das kam, bevor Dart lief (Prozess wurde dafür gestartet).
  Future<bool> takePendingWake();

  /// Kette fertig: ohne Oberfläche darf Android die Engine und den Prozess beenden.
  Future<void> done();
}

class ChannelWakeSource implements WakeSource {
  ChannelWakeSource() {
    _ch.setMethodCallHandler((call) async {
      if (call.method == 'deviceAppeared') _events.add(null);
    });
  }

  static const _ch = MethodChannel('de.dictula/wake');
  final _events = StreamController<void>.broadcast();

  @override
  Stream<void> get events => _events.stream;

  @override
  Future<bool> supported() async {
    try {
      return await _ch.invokeMethod<bool>('isSupported') ?? false;
    } on MissingPluginException {
      return false;
    }
  }

  @override
  Future<WakeEnableResult> enable(String deviceId) async {
    try {
      final r = await _ch.invokeMethod<String>('enable', {'address': deviceId});
      return WakeEnableResult.values.firstWhere((e) => e.name == r, orElse: () => WakeEnableResult.rejected);
    } on PlatformException {
      return WakeEnableResult.rejected;
    } on MissingPluginException {
      return WakeEnableResult.unsupported;
    }
  }

  @override
  Future<void> disable() async {
    try {
      await _ch.invokeMethod<void>('disable');
    } on Object {
      // nichts zugeordnet oder kein Android
    }
  }

  @override
  Future<bool> takePendingWake() async {
    try {
      return await _ch.invokeMethod<bool>('takePendingWake') ?? false;
    } on MissingPluginException {
      return false;
    }
  }

  @override
  Future<void> done() async {
    try {
      await _ch.invokeMethod<void>('done');
    } on MissingPluginException {
      // kein Android
    }
  }
}
