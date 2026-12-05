/// Wählbare Modelle (Spracherkennung Task_22, KI-Assistent Task_23): Katalog, aktives Modell (SharedPreferences), Laden und
/// Löschen je Modell mit Fortschritt und Fehlergrund für den Screen „Spracherkennung“.
library;

import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'model_manager.dart';

class AsrModels extends ChangeNotifier {
  AsrModels(
    this.manager, {
    this.catalog = asrCatalog,
    Future<void> Function(AsrModelSpec, void Function(double))? download,
    this.onBusy,
    this.prefsKey = 'asr_model',
  }) : _download = download ?? ((s, p) => manager.ensure(s, onProgress: p, retries: 5));

  final ModelManager manager;
  final List<AsrModelSpec> catalog;
  final Future<void> Function(AsrModelSpec, void Function(double)) _download;

  /// Während eines Downloads (Foreground Service an/aus, damit Android ihn nicht abbricht).
  final Future<void> Function(bool busy)? onBusy;

  /// SharedPreferences-Schlüssel des aktiven Modells (eigener je Katalog).
  final String prefsKey;

  late AsrModelSpec _active = catalog.first;
  final Set<String> _ready = {};
  final Map<String, double> _progress = {};
  final Map<String, Object> _errors = {};
  bool _disposed = false;

  AsrModelSpec get active => _active;
  bool isReady(AsrModelSpec s) => _ready.contains(s.name);
  bool get activeReady => isReady(_active);
  double? progressOf(AsrModelSpec s) => _progress[s.name];
  Object? errorOf(AsrModelSpec s) => _errors[s.name];

  Future<void> init() async {
    final name = (await SharedPreferences.getInstance()).getString(prefsKey);
    _active = catalog.firstWhere((s) => s.name == name, orElse: () => catalog.first);
    await _refresh();
  }

  Future<void> _refresh() async {
    _ready
      ..clear()
      ..addAll([
        for (final s in catalog)
          if (await manager.isReady(s)) s.name,
      ]);
    _notify();
  }

  Future<void> select(AsrModelSpec s) async {
    _active = s;
    await (await SharedPreferences.getInstance()).setString(prefsKey, s.name);
    _notify();
  }

  Future<void> load(AsrModelSpec s) async {
    if (_progress.containsKey(s.name)) return;
    _errors.remove(s.name);
    _progress[s.name] = 0;
    _notify();
    await onBusy?.call(true);
    try {
      await _download(s, (p) {
        _progress[s.name] = p;
        _notify();
      });
    } catch (e) {
      _errors[s.name] = e;
    } finally {
      _progress.remove(s.name);
      await onBusy?.call(false);
      await _refresh();
    }
  }

  Future<void> delete(AsrModelSpec s) async {
    if (s.name == _active.name) throw StateError('Aktives Modell kann nicht gelöscht werden');
    await manager.delete(s);
    await _refresh();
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
