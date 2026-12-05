/// Einstellungen „Gerät & Energie“ (Task_16): CONFIG-Werte lesen/setzen (docs/protocol.md,
/// Konfiguration), Firmware/Speicher/Akku anzeigen, „Akku ist voll“, Kopplung löschen.
/// Ohne Verbindung bleiben die zuletzt gelesenen Werte sichtbar (SharedPreferences).
library;

import 'dart:convert';

import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../ble/device_connection.dart';
import '../protocol/messages.dart';
import '../sync/sync_controller.dart' show DeviceStorage;

const int cfgHoldMsKey = cfgHoldMs;
const int cfgSleepModeKey = cfgSleepMode;
const int cfgImuThresholdKey = cfgImuWakeThreshold;
const int cfgImuSourceKey = cfgImuWakeSource;
const int cfgAwakeWindowKey = cfgAwakeWindowS;
const int cfgNoteTimeoutKey = cfgNoteTimeoutMin;

/// Ab diesem Firmware-Build heißt note_timeout_min 0 „aus“; ältere begrenzen 0 auf 1 min.
const int noteOffMinFirmware = 15;

/// Bereiche begrenzen, Aufzählungen prüfen (wie die Firmware, docs/protocol.md).
int clampConfig(int key, int value) {
  switch (key) {
    case cfgHoldMsKey:
      return value.clamp(500, 2000);
    case cfgAwakeWindowKey:
      return value.clamp(15, 600);
    case cfgNoteTimeoutKey:
      return value <= 0 ? 0 : value.clamp(1, 60); // 0 = nur manuell abschließen
    case cfgSleepModeKey:
      if (value < 0 || value > 1) throw ArgumentError.value(value, 'sleep_mode');
      return value;
    case cfgImuThresholdKey:
      if (value < 0 || value > 2) throw ArgumentError.value(value, 'imu_wake_threshold');
      return value;
    case cfgImuSourceKey:
      if (value != 0) throw ArgumentError.value(value, 'imu_wake_source', 'nur Bewegung unterstützt');
      return value;
    default:
      throw ArgumentError.value(key, 'key');
  }
}

/// Standby-Schätzung je Schlafmodus (docs/architecture.md, Kennzahlen, 200 mAh).
String standbyText(int sleepMode) => sleepMode == 1
    ? 'Tiefschlaf, Bewegung weckt. Standby ca. 52–74 Tage (geschätzt).'
    : 'Leichter Schlaf, der Knopf weckt. Standby ca. 33 Tage (geschätzt).';

class SettingsError {
  const SettingsError(this.key, this.value);
  final int key;
  final int value;
}

class DeviceSettings extends ChangeNotifier {
  DeviceSettings(this.connection);

  final DeviceConnection connection;
  static const _prefsKey = 'device.settings';

  Map<int, int> values = {};
  int? firmware;
  int? batteryPct;
  bool batteryLow = false;
  DeviceStorage? storage;
  DateTime? lastSeen;

  /// Schlüssel, dessen Wert gerade übertragen wird.
  int? saving;
  SettingsError? error;
  bool _disposed = false;

  bool get offline => connection.state != LinkState.connected || connection.client == null;

  Future<void> load() async {
    final c = connection.client;
    if (c == null) {
      await _loadCache();
      _notify();
      return;
    }
    try {
      for (final k in [cfgHoldMsKey, cfgSleepModeKey, cfgImuThresholdKey, cfgImuSourceKey, cfgAwakeWindowKey]) {
        values[k] = await c.config(k);
      }
      try {
        values[cfgNoteTimeoutKey] = await c.config(cfgNoteTimeoutKey);
      } catch (_) {
        values.remove(cfgNoteTimeoutKey); // Firmware vor Task_26 kennt den Schlüssel nicht
      }
      firmware = (await c.hello()).fw;
      final st = await c.status();
      batteryPct = st.batteryKnown ? st.batteryPct : null;
      batteryLow = st.batteryLow;
      storage = DeviceStorage(
        usedPercent: (st.sectorsUsed * 100 / st.sectorsTotal).round(),
        freeMinutes: st.sectorsFree * DeviceStorage.sectorBytes ~/ DeviceStorage.bytesPerSecond ~/ 60,
      );
      lastSeen = DateTime.now();
      await _saveCache();
    } catch (_) {
      await _loadCache();
    }
    _notify();
  }

  /// Setzt einen Wert; bei Fehler bleibt der alte Wert und [error] nennt den Schlüssel.
  Future<void> set(int key, int value) async {
    final v = clampConfig(key, value);
    final c = connection.client;
    saving = key;
    error = null;
    _notify();
    try {
      if (c == null) throw StateError('nicht verbunden');
      values[key] = await c.config(key, v);
      lastSeen = DateTime.now();
      await _saveCache();
    } catch (_) {
      error = SettingsError(key, v);
    } finally {
      saving = null;
      _notify();
    }
  }

  Future<void> retry() async {
    final e = error;
    if (e != null) await set(e.key, e.value);
  }

  Future<int> batteryFull() async {
    final c = connection.client;
    if (c == null) throw StateError('nicht verbunden');
    batteryPct = await c.batteryFull();
    batteryLow = false;
    _notify();
    return batteryPct!;
  }

  /// Gerät vergisst das Handy, Handy vergisst das Gerät (Bond und gespeicherte Adresse).
  Future<void> unpair() async {
    final c = connection.client;
    if (c != null) {
      try {
        await c.unpair();
      } catch (_) {
        // Gerät nicht erreichbar: lokal trotzdem vergessen; neu koppeln braucht ohnehin den Dreifachklick
      }
    }
    await connection.forget();
    final p = await SharedPreferences.getInstance();
    await p.remove(_prefsKey);
    values = {};
    _notify();
  }

  Future<void> _saveCache() async {
    final p = await SharedPreferences.getInstance();
    await p.setString(
      _prefsKey,
      jsonEncode({
        'values': values.map((k, v) => MapEntry('$k', v)),
        'firmware': firmware,
        'battery': batteryPct,
        'used': storage?.usedPercent,
        'free': storage?.freeMinutes,
        'seen': lastSeen?.millisecondsSinceEpoch,
      }),
    );
  }

  Future<void> _loadCache() async {
    final p = await SharedPreferences.getInstance();
    final raw = p.getString(_prefsKey);
    if (raw == null) return;
    try {
      final j = jsonDecode(raw) as Map<String, dynamic>;
      values = (j['values'] as Map).map((k, v) => MapEntry(int.parse(k as String), v as int));
      firmware = j['firmware'] as int?;
      batteryPct = j['battery'] as int?;
      if (j['used'] != null) {
        storage = DeviceStorage(usedPercent: j['used'] as int, freeMinutes: j['free'] as int);
      }
      final seen = j['seen'] as int?;
      lastSeen = seen == null ? null : DateTime.fromMillisecondsSinceEpoch(seen);
    } catch (_) {}
  }

  void _notify() {
    if (!_disposed) notifyListeners();
  }

  @override
  void dispose() {
    _disposed = true;
    super.dispose();
  }
}
