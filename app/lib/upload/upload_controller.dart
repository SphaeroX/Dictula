/// Upload in der App: Zugang, Lauf nach jeder Transkription, Status je Aufnahme für Liste und Detail.
library;

import 'package:flutter/foundation.dart';

import '../storage/recording_store.dart';
import 'cloud_config.dart';
import 'upload_queue.dart';

class UploadController extends ChangeNotifier {
  UploadController(
    this.store,
    this.configStore, {
    ObjectStore Function(R2Config)? bucketFor,
    this.extraFields,
    this.holdBack,
  }) : bucketFor = bucketFor ?? R2ObjectStore.new;

  /// Titel, Ordner und KI-Anweisung je Aufnahme fürs Frontmatter (Task_21).
  final Map<String, String> Function(Recording)? extraFields;

  /// Aufnahmen, die noch auf den KI-Assistenten warten (Task_23).
  final bool Function(Recording)? holdBack;

  final RecordingStore store;
  final CloudConfigStore configStore;
  final ObjectStore Function(R2Config) bucketFor;

  R2Config? _config;
  final Set<int> _done = {};
  int? current;
  Future<int>? _running;
  bool _disposed = false;
  Object? lastError;

  bool get configured => _config != null;
  R2Config? get config => _config;
  bool isUploaded(int recId) => _done.contains(recId);

  UploadQueue? _queue() =>
      _config == null ? null : UploadQueue(store, bucketFor(_config!), extraFields: extraFields, holdBack: holdBack);

  Future<void> init() async {
    _config = await configStore.load();
    await refresh();
  }

  Future<void> refresh() async {
    final q = UploadQueue(store, _NoBucket());
    _done
      ..clear()
      ..addAll([
        for (final r in await store.list())
          if (await q.isUploaded(r)) r.recId,
      ]);
    _notify();
  }

  Future<void> saveConfig(R2Config c) async {
    await configStore.save(c);
    _config = await configStore.load();
    _notify();
  }

  Future<int> run() async {
    if (_running != null) {
      await _running;
      return 0;
    }
    final q = _queue();
    if (q == null) return 0;
    final f = q.runOnce(
      onChange: () {
        current = q.current;
        refresh();
      },
    );
    _running = f;
    try {
      return await f;
    } finally {
      _running = null;
      current = null;
      await refresh();
    }
  }

  Future<void> reupload(Recording r) async {
    final q = _queue();
    if (q == null) throw StateError('Cloud-Ablage nicht eingerichtet');
    current = r.recId;
    _notify();
    try {
      await q.reupload(r);
      lastError = null;
    } catch (e) {
      lastError = e;
      rethrow;
    } finally {
      current = null;
      await refresh();
    }
  }

  /// Erneut an die Claude-Routine senden (Ordner mit KI-Anweisung, Task_21).
  Future<void> resend(Recording r) async {
    final q = _queue();
    if (q == null) return;
    current = r.recId;
    _notify();
    try {
      await q.resend(r);
      lastError = null;
    } catch (e) {
      lastError = e;
    } finally {
      current = null;
      await refresh();
    }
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

class _NoBucket implements ObjectStore {
  @override
  Future<void> put(String key, Uint8List body, String contentType) => throw UnsupportedError('nur Status');
}
