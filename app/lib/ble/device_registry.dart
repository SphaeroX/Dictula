/// Merkt sich das gekoppelte Gerät (eine BLE-Adresse; die Schlüssel hält Android).
library;

import 'package:shared_preferences/shared_preferences.dart';

class PairedDevice {
  const PairedDevice(this.id, this.name);
  final String id;
  final String name;
}

class DeviceRegistry {
  static const _kId = 'device.id';
  static const _kName = 'device.name';

  Future<PairedDevice?> load() async {
    final p = await SharedPreferences.getInstance();
    final id = p.getString(_kId);
    if (id == null) return null;
    return PairedDevice(id, p.getString(_kName) ?? 'Dictula');
  }

  Future<void> save(String id, String name) async {
    final p = await SharedPreferences.getInstance();
    await p.setString(_kId, id);
    await p.setString(_kName, name);
  }

  Future<void> clear() async {
    final p = await SharedPreferences.getInstance();
    await p.remove(_kId);
    await p.remove(_kName);
  }
}
