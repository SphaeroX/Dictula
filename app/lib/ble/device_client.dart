/// Protokoll-Client über einem [ByteLink] (Gegenstück zu tools/dictula_cli/client.py).
/// Mehrere Anfragen dürfen gleichzeitig offen sein (Pipelining, docs/protocol.md);
/// Antworten werden über `seq` zugeordnet.
library;

import 'dart:async';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';

import '../protocol/frame.dart';
import '../protocol/messages.dart';
import 'link.dart';

class ProtocolException implements Exception {
  ProtocolException(this.message);
  final String message;
  @override
  String toString() => 'ProtocolException: $message';
}

/// Das Gerät hat geantwortet, aber mit einem Fehlerstatus.
class DeviceError implements Exception {
  DeviceError(this.command, this.status);
  final int command;
  final int status;
  String get statusName => statusNames[status] ?? '?';
  @override
  String toString() => 'DeviceError: Befehl 0x${command.toRadixString(16)} → $statusName';
}

class DeviceClient {
  DeviceClient(this._link, {this.timeout = const Duration(seconds: 3), this.retries = 3}) {
    _sub = _link.incoming.listen(_onData, onDone: _onClosed, onError: (_) => _onClosed());
  }

  final ByteLink _link;
  final Duration timeout;
  final int retries;
  final _parser = FrameParser();
  final _pending = <int, ({int type, Completer<Uint8List> done})>{};
  late final StreamSubscription<Uint8List> _sub;
  int _seq = 0;
  bool _closed = false;

  bool get isClosed => _closed;

  /// Läuft ab, wenn die Verbindung endet (Gerät trennt oder [close]).
  final Completer<void> _closedSignal = Completer<void>();
  Future<void> get done => _closedSignal.future;

  void _onData(Uint8List data) {
    for (final f in _parser.feed(data)) {
      final p = _pending[f.seq];
      if (p != null && f.type == (p.type | respFlag)) {
        _pending.remove(f.seq);
        p.done.complete(f.payload);
      }
    }
  }

  void _onClosed() {
    if (_closed) return;
    _closed = true;
    for (final p in _pending.values) {
      p.done.completeError(ProtocolException('Verbindung getrennt'));
    }
    _pending.clear();
    if (!_closedSignal.isCompleted) _closedSignal.complete();
  }

  Future<void> close() async {
    _onClosed();
    await _sub.cancel();
    await _link.close();
  }

  /// Schickt einen Befehl und liefert die Antwort-Nutzdaten (erstes Byte = Status).
  /// Nach Timeout wird mit neuer `seq` wiederholt; alle Befehle sind wiederholbar.
  Future<Uint8List> request(int type, [Uint8List? payload, Duration? wait]) async {
    for (var attempt = 0; attempt < retries; attempt++) {
      if (_closed) throw ProtocolException('Verbindung getrennt');
      _seq = (_seq + 1) & 0xFFFF;
      final seq = _seq;
      final done = Completer<Uint8List>();
      _pending[seq] = (type: type, done: done);
      final frame = encodeFrame(type, seq, payload);
      try {
        for (var i = 0; i < frame.length; i += _link.maxWrite) {
          final end = i + _link.maxWrite < frame.length ? i + _link.maxWrite : frame.length;
          await _link.write(Uint8List.sublistView(frame, i, end));
        }
      } catch (e) {
        _pending.remove(seq);
        _onClosed();
        throw ProtocolException('Schreiben fehlgeschlagen: $e');
      }
      try {
        return await done.future.timeout(wait ?? timeout);
      } on TimeoutException {
        _pending.remove(seq);
      }
    }
    throw ProtocolException('keine Antwort auf Befehl 0x${type.toRadixString(16)}');
  }

  Future<Uint8List> _ok(int type, [Uint8List? payload, Duration? wait]) async {
    final p = await request(type, payload, wait);
    if (p.isEmpty) throw ProtocolException('leere Antwort');
    if (p[0] != stOk) throw DeviceError(type, p[0]);
    return p;
  }

  Future<Hello> hello() async => Hello.fromPayload(await _ok(cmdHello));

  /// Liefert `time_state` des Geräts.
  Future<int> setTime(int unixMs) async => (await _ok(cmdSetTime, setTimePayload(unixMs)))[1];

  Future<DeviceStatus> status() async => DeviceStatus.fromPayload(await _ok(cmdStatus));

  /// Alle Aufnahmen auf dem Gerät, aufsteigend (LIST blättern bis `count` = 0).
  Future<List<ListEntry>> listAll({int pageSize = 64}) async {
    final out = <ListEntry>[];
    var after = 0;
    while (true) {
      final p = await _ok(cmdList, listPayload(after, pageSize));
      final n = p[1];
      if (n == 0) return out;
      for (var i = 0; i < n; i++) {
        out.add(ListEntry.fromBytes(p, 2 + i * ListEntry.size));
      }
      after = out.last.recId;
    }
  }

  Future<Uint8List> read(int recId, int offset, int length) async {
    final p = await _ok(cmdRead, readPayload(recId, offset, length));
    final bd = ByteData.sublistView(p);
    if (bd.getUint32(1, Endian.little) != recId || bd.getUint32(5, Endian.little) != offset) {
      throw ProtocolException('READ-Antwort passt nicht zur Anfrage');
    }
    return Uint8List.sublistView(p, 9);
  }

  /// Liest `[start, end)` mit bis zu [window] gleichzeitigen READs (verdeckt die BLE-Laufzeit)
  /// und liefert die Blöcke in Reihenfolge.
  Stream<Uint8List> readRange(int recId, int start, int end, {int chunk = 2048, int window = 6}) async* {
    final pending = <Future<Uint8List>>[];
    var next = start;
    var delivered = start;
    void fill() {
      while (pending.length < window && next < end) {
        final n = end - next < chunk ? end - next : chunk;
        // Fehler nachfolgender Anfragen erst beim Abholen melden, nicht als unbehandelt.
        pending.add(read(recId, next, n)..ignore());
        next += n;
      }
    }

    fill();
    try {
      while (pending.isNotEmpty) {
        final blk = await pending.removeAt(0);
        if (blk.isEmpty) throw ProtocolException('READ lieferte bei $delivered keine Daten');
        delivered += blk.length;
        yield blk;
        fill();
      }
    } finally {
      pending.clear();
    }
  }

  /// Liefert den Status (OK, NOT_FOUND = schon bestätigt, CRC_MISMATCH …) statt zu werfen.
  Future<int> commit(int recId, int crc) async =>
      (await request(cmdCommit, commitPayload(recId, crc), const Duration(seconds: 15)))[0];

  Future<int> discard(int recId) async => (await request(cmdDiscard, discardPayload(recId)))[0];

  /// Akkuschätzung auf 100 % setzen (nach vollem Laden); liefert den neuen Stand.
  Future<int> batteryFull() async => BatteryFull.fromPayload(await _ok(cmdBatteryFull)).percent;

  /// Task_26: offene Notiz abschließen. Liefert den Status (OK, BUSY, UNKNOWN_CMD bei alter Firmware).
  Future<int> noteClose() async => (await request(cmdNoteClose, Uint8List(0)))[0];

  /// Alle Bonds auf dem Gerät löschen; das Gerät trennt danach.
  Future<void> unpair() async => _ok(cmdUnpair);

  /// Firmware-Update (docs/protocol.md, OTA): BEGIN (Gerät meldet Startoffset, > 0 = Fortsetzen),
  /// DATA lückenlos, END. Nach OK startet das Gerät neu.
  Future<void> ota(Uint8List image, {int chunk = 4092, void Function(int done)? onProgress}) async {
    final sha = Uint8List.fromList(sha256.convert(image).bytes);
    final b = OtaOffset.fromPayload(
      await _ok(cmdOtaBegin, otaBeginPayload(image.length, sha), const Duration(seconds: 30)),
    );
    var off = b.offset;
    onProgress?.call(off);
    while (off < image.length) {
      final end = off + chunk < image.length ? off + chunk : image.length;
      final r = OtaOffset.fromPayload(
        await request(
          cmdOtaData,
          otaDataPayload(off, Uint8List.sublistView(image, off, end)),
          const Duration(seconds: 10),
        ),
      );
      if (r.status == stBadArg && r.offset <= image.length) {
        off = r.offset; // Gerät erwartet einen anderen Offset
        continue;
      }
      if (r.status != stOk) throw DeviceError(cmdOtaData, r.status);
      off = r.offset;
      onProgress?.call(off);
    }
    await _ok(cmdOtaEnd, null, const Duration(seconds: 30));
  }

  /// Liest (value == null) oder setzt einen CONFIG-Wert; liefert den gespeicherten Wert.
  Future<int> config(int key, [int? value]) async {
    final p = value == null
        ? await _ok(cmdConfigGet, configGetPayload(key))
        : await _ok(cmdConfigSet, configSetPayload(key, value));
    return ConfigResult.fromPayload(p).value;
  }
}
