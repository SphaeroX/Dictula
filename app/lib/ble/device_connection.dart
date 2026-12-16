/// Hält die Verbindung zum gekoppelten Gerät: verbindet beim Start, setzt bei jedem
/// Connect die Uhr (`SET_TIME`) und versucht es periodisch erneut, solange das Gerät
/// nicht advertised (es ist nur in Fenstern sichtbar, docs/protocol.md).
library;

import 'dart:async';

import 'package:flutter/foundation.dart';

import '../protocol/messages.dart';
import 'central.dart';
import 'device_client.dart';
import 'device_registry.dart';

enum LinkState { none, disconnected, connecting, connected }

class DeviceConnection extends ChangeNotifier {
  DeviceConnection(
    this._central,
    this._registry, {
    int Function()? now,
    this.retryInterval = const Duration(seconds: 15),
    this.timeout = const Duration(seconds: 3),
  }) : _now = now ?? (() => DateTime.now().millisecondsSinceEpoch);

  final DictulaCentral _central;
  final DeviceRegistry _registry;
  final int Function() _now;
  final Duration retryInterval;
  final Duration timeout;

  LinkState _state = LinkState.none;
  PairedDevice? _device;
  DeviceClient? _client;
  Hello? hello;
  DeviceStatus? status;
  Object? lastError;
  Timer? _retry;
  bool _disposed = false;
  bool _suspended = false;
  Future<bool>? _connecting;

  LinkState get state => _state;
  String? get deviceName => _device?.name;
  String? get deviceId => _device?.id;
  DeviceClient? get client => _client;

  void _set(LinkState s) {
    if (_disposed) return;
    _state = s;
    notifyListeners();
  }

  Future<void> start() async {
    if (await loadPaired()) await connect();
  }

  /// Lädt das gekoppelte Gerät ohne zu verbinden; false = keins gekoppelt ([LinkState.none]).
  Future<bool> loadPaired() async {
    _device = await _registry.load();
    if (_device == null) {
      _set(LinkState.none);
      return false;
    }
    _set(LinkState.disconnected);
    return true;
  }

  /// Ein Verbindungsversuch; bei Misserfolg wird ein neuer geplant.
  Future<bool> connect() => _connecting ??= _connect().whenComplete(() => _connecting = null);

  Future<bool> _connect() async {
    final d = _device;
    if (d == null || _disposed) return false;
    _suspended = false;
    if (_state == LinkState.connected) return true;
    _retry?.cancel();
    _set(LinkState.connecting);
    try {
      final link = await _central.connect(d.id);
      await _attach(DeviceClient(link, timeout: timeout));
      return true;
    } catch (e) {
      lastError = e;
      _set(LinkState.disconnected);
      _scheduleRetry();
      return false;
    }
  }

  /// Nach erfolgreicher Kopplung: Gerät merken und die bestehende Verbindung übernehmen.
  Future<void> adopt(String id, String name, DeviceClient client) async {
    await _registry.save(id, name);
    _device = PairedDevice(id, name);
    _retry?.cancel();
    await _attach(client);
  }

  Future<void> _attach(DeviceClient c) async {
    try {
      hello = await c.hello();
      await c.setTime(_now());
      status = await c.status();
    } catch (_) {
      await c.close();
      rethrow;
    }
    _client = c;
    lastError = null;
    _set(LinkState.connected);
    unawaited(
      c.done.then((_) {
        if (_client != c) return;
        _client = null;
        if (_device == null || _disposed) return;
        _set(LinkState.disconnected);
        _scheduleRetry();
      }),
    );
  }

  Future<void> refreshStatus() async {
    final c = _client;
    if (c == null) return;
    status = await c.status();
    notifyListeners();
  }

  /// Trennt und plant keinen neuen Versuch, bis [connect] wieder gerufen wird (Task_24: Ende der
  /// Weck-Kette ohne Oberfläche, der Prozess darf danach beendet werden).
  Future<void> suspend() async {
    _suspended = true;
    _retry?.cancel();
    final c = _client;
    _client = null;
    await c?.close();
    if (_device != null) _set(LinkState.disconnected);
  }

  void _scheduleRetry() {
    if (_disposed || _suspended || _device == null) return;
    _retry?.cancel();
    _retry = Timer(retryInterval, () => connect());
  }

  /// Bond löschen und Gerät vergessen (neu koppeln über den Einrichtungs-Screen).
  Future<void> forget() async {
    final d = _device;
    _device = null;
    _retry?.cancel();
    final c = _client;
    _client = null;
    await c?.close();
    if (d != null) await _central.forget(d.id);
    await _registry.clear();
    hello = null;
    status = null;
    _set(LinkState.none);
  }

  @override
  void dispose() {
    _disposed = true;
    _retry?.cancel();
    _client?.close();
    super.dispose();
  }
}
