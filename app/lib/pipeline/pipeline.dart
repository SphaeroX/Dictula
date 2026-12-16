/// Kette nach dem Sync: Spracherkennung → KI-Assistent → Upload (Task_24: aus dem Widget gelöst,
/// damit sie auch ohne Oberfläche läuft, z. B. nach dem Wecken durch das Gerät).
/// Assistent und Upload kommen als Funktionen herein (Tests); `run()` der Controller hängt sich
/// an einen laufenden Durchgang an, mehrfaches Anstoßen ist deshalb harmlos.
library;

import '../sync/sync_controller.dart';
import '../transcribe/transcription_controller.dart';

class Pipeline {
  Pipeline({this.sync, this.transcription, this.assist, this.upload, this.uploadInit});

  final SyncController? sync;
  final TranscriptionController? transcription;

  /// KI-Assistent (Titel, Ordner); null = kein Assistent, dann Upload nach jeder Erkennung.
  final Future<void> Function()? assist;
  final Future<void> Function()? upload;
  final Future<void> Function()? uploadInit;

  bool _attached = false;
  bool _manual = false;
  int _syncRuns = 0;
  int? _lastTranscribing;

  /// Hängt die Kette an Sync und Spracherkennung (einmal je Prozess).
  void attach() {
    if (_attached) return;
    _attached = true;
    _syncRuns = sync?.completedRuns ?? 0;
    sync?.addListener(_afterSync);
    transcription?.addListener(_afterTranscription);
  }

  void detach() {
    if (!_attached) return;
    _attached = false;
    sync?.removeListener(_afterSync);
    transcription?.removeListener(_afterTranscription);
  }

  void _afterSync() {
    final s = sync!;
    if (s.completedRuns != _syncRuns) {
      _syncRuns = s.completedRuns;
      if (!_manual) transcription?.run();
    }
  }

  /// Nach jeder fertigen Erkennung hochladen; mit KI-Assistent erst, wenn die Warteschlange leer
  /// ist (Spracherkennung und Sprachmodell nicht gleichzeitig im Speicher), dann Assistent → Upload.
  void _afterTranscription() {
    final now = transcription!.current;
    if (!_manual && _lastTranscribing != null && now != _lastTranscribing) {
      if (assist == null) {
        upload?.call();
      } else if (now == null) {
        assistThenUpload();
      }
    }
    _lastTranscribing = now;
  }

  Future<void> assistThenUpload() async {
    await assist?.call();
    await upload?.call();
  }

  /// Beim Start: Stand laden, offene Erkennungen abarbeiten, dann Assistent und offene Uploads.
  Future<void> start() async {
    await uploadInit?.call();
    final tr = transcription;
    if (tr != null) {
      await tr.init();
      await tr.run();
    }
    await assistThenUpload();
  }

  /// Wie nach einem Sync, aber mit Rückkehr, wenn alles fertig ist (Weck-Kette, Task_24).
  /// [first] (verbinden, Sync) läuft vorher; solange schweigen die Listener, damit jeder Schritt
  /// genau einmal läuft.
  Future<void> runAfterSync({Future<void> Function()? first}) async {
    _manual = true;
    try {
      await first?.call();
      await transcription?.run();
      await assistThenUpload();
    } finally {
      _manual = false;
    }
  }
}
