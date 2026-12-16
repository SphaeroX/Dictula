// Simuliertes Dictula hinter einem ByteLink: setzt Anfragen aus beliebig gestückelten
// Writes zusammen und antwortet in Notifications <= maxWrite (wie die Firmware über BLE).
import 'dart:async';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:dictula/ble/link.dart';
import 'package:dictula/protocol/crc32.dart';
import 'package:dictula/protocol/frame.dart';
import 'package:dictula/protocol/messages.dart';

class FakeRecording {
  FakeRecording(this.recId, this.data, {this.unixS = 0, this.timeFlags = 0, this.codec = 0});
  final int recId;
  final Uint8List data;
  final int unixS, timeFlags, codec;
  int frames = 0;
  int rtcMs = 5000;
  int bootId = 3;
  bool synced = false;

  /// Task_26: Segment einer Notiz (Notiz = recId - noteOff).
  int noteOff = 0;

  /// Task_26: gehört zur offenen Notiz, LIST verschweigt es bis NOTE_CLOSE.
  bool open = false;
}

class FakeDevice implements ByteLink {
  FakeDevice({this.maxWrite = 244, this.bootId = 3, this.fw = 8, this.hw = 0, List<FakeRecording>? recordings})
    : recordings = recordings ?? [] {
    if (hw == 1) config.addAll({2: 1, 7: 24}); // Task_35: V2 schläft tief, Opus 24 kbps
  }

  /// Neue Verbindung zum selben Gerät (gleicher Speicher, frischer Link).
  FakeDevice reconnect() {
    final old = config; // Konfiguration liegt im NVS des Geräts und überlebt Verbindungen
    // nach erfolgreichem Update startet das Gerät mit der nächsten Build-Nummer
    return FakeDevice(maxWrite: maxWrite, bootId: bootId, fw: otaEnded ? fw + 1 : fw, hw: hw, recordings: recordings)
      ..corruptCommit = corruptCommit
      ..batteryPct = batteryPct
      ..charging = charging
      ..sleepMode = sleepMode
      ..config.addAll(old)
      ..restartAfterOta = restartAfterOta;
  }

  @override
  final int maxWrite;
  final int bootId;
  final int fw;

  /// Task_35: Hardware-Version im HELLO (0 = V1 ohne hw-Byte wie ältere Firmware, 1 = V2).
  final int hw;

  /// Task_35: STATUS-Bit 4 (V2 lädt).
  bool charging = false;
  final _rx = StreamController<Uint8List>.broadcast();
  final _parser = FrameParser();

  /// Empfangene Befehle (type) in Reihenfolge.
  final List<int> commands = [];
  final List<int> writeSizes = [];
  int? lastSetTimeMs;
  int timeState = 0;
  int sleepMode = 0;
  int batteryPct = 255;
  bool closed = false;
  final List<FakeRecording> recordings;
  final Map<int, int> config = {1: 1000, 2: 0, 3: 1, 4: 0, 5: 60, 6: 10};

  /// Antworten auf die nächsten n Befehle verschlucken (verlorene Notification).
  int dropNext = 0;

  /// Antworten in umgekehrter Reihenfolge zurückhalten, bis so viele gesammelt sind.
  int reorderBatch = 0;
  final List<Uint8List> _held = [];

  /// Gerät antwortet überhaupt nicht.
  bool mute = false;

  /// Nach so vielen READ-Antworten bricht die Verbindung ab (null = nie).
  int? dropAfterReads;
  int reads = 0;
  final List<int> readOffsets = [];

  /// COMMIT meldet immer CRC_MISMATCH (Daten auf dem Gerät anders als beim Host).
  bool corruptCommit = false;
  final List<int> commits = [];

  /// Simuliertes Firmware-Update (Task_19).
  int otaSize = 0;
  Uint8List otaSha = Uint8List(0);
  final BytesBuilder otaImage = BytesBuilder();
  bool otaEnded = false;
  final List<int> otaBegins = [];
  bool otaCorrupt = false;
  bool unpaired = false;
  int noteCloseCalls = 0;

  /// false = ältere Firmware ohne NOTE_CLOSE (UNKNOWN_CMD).
  bool supportsNoteClose = true;
  bool restartAfterOta = false;

  @override
  Stream<Uint8List> get incoming => _rx.stream;

  @override
  Future<void> write(Uint8List data) async {
    if (closed) throw StateError('Link geschlossen');
    writeSizes.add(data.length);
    for (final f in _parser.feed(data).toList()) {
      if (closed) return;
      commands.add(f.type);
      final rsp = _handle(f);
      if (mute) continue;
      if (dropNext > 0) {
        dropNext--;
        continue;
      }
      final frame = encodeFrame(f.type | respFlag, f.seq, rsp);
      if (reorderBatch > 0) {
        _held.add(frame);
        if (_held.length >= reorderBatch) {
          for (final h in _held.reversed) {
            _send(h);
          }
          _held.clear();
        }
        continue;
      }
      _send(frame);
      if (f.type == cmdRead && dropAfterReads != null && ++reads >= dropAfterReads!) {
        scheduleMicrotask(dropConnection);
        return;
      }
    }
  }

  void _send(Uint8List frame) {
    scheduleMicrotask(() {
      if (_rx.isClosed) return;
      for (var i = 0; i < frame.length; i += maxWrite) {
        _rx.add(Uint8List.sublistView(frame, i, (i + maxWrite).clamp(0, frame.length)));
      }
    });
  }

  @override
  Future<void> close() async {
    closed = true;
  }

  /// Gerät trennt von sich aus (z. B. außerhalb des Pairing-Fensters).
  void dropConnection() {
    if (_rx.isClosed) return;
    closed = true;
    _rx.close();
  }

  /// Simulierte Aufnahme: Frame-Strom aus [packets] (je `[len u16][Paket]`).
  FakeRecording addRecording(List<List<int>> packets, {int unixS = 0, int timeFlags = 0, int codec = 0}) {
    final b = BytesBuilder();
    for (final p in packets) {
      b
        ..addByte(p.length & 0xFF)
        ..addByte(p.length >> 8)
        ..add(p);
    }
    final id = recordings.isEmpty ? 1 : recordings.last.recId + 1;
    final r = FakeRecording(id, b.toBytes(), unixS: unixS, timeFlags: timeFlags, codec: codec)..frames = packets.length;
    recordings.add(r);
    return r;
  }

  static bool _eq(List<int> a, List<int> b) {
    if (a.length != b.length) return false;
    for (var i = 0; i < a.length; i++) {
      if (a[i] != b[i]) return false;
    }
    return true;
  }

  Uint8List _handle(Frame f) {
    final p = ByteData.sublistView(f.payload);
    const le = Endian.little;
    switch (f.type) {
      case cmdHello:
        final b = ByteData(hw == 0 ? 18 : 19)
          ..setUint8(0, stOk)
          ..setUint8(1, 1)
          ..setUint32(2, fw, le)
          ..setUint32(6, bootId, le)
          ..setUint32(10, 123456, le)
          ..setUint8(14, timeState)
          ..setUint8(15, 0)
          ..setUint16(16, 4096, le);
        if (hw != 0) b.setUint8(18, hw);
        return b.buffer.asUint8List();
      case cmdSetTime:
        lastSetTimeMs = p.getUint64(0, le);
        timeState = 2;
        return Uint8List.fromList([stOk, timeState]);
      case cmdStatus:
        final used = recordings.where((r) => !r.synced).length * 4;
        final b = ByteData(17)
          ..setUint8(0, stOk)
          ..setUint16(1, 4096, le)
          ..setUint16(3, used, le)
          ..setUint16(5, 4096 - used, le)
          ..setUint16(7, recordings.where((r) => !r.synced).length, le)
          ..setUint8(9, 0)
          ..setUint8(10, batteryPct)
          ..setUint32(11, 3600, le)
          ..setUint8(15, (timeState == 2 ? 0x04 : 0) | (charging ? 0x10 : 0))
          ..setUint8(16, sleepMode);
        return b.buffer.asUint8List();
      case cmdConfigGet:
      case cmdConfigSet:
        final key = p.getUint16(0, le);
        if (!config.containsKey(key)) return Uint8List.fromList([stBadArg]);
        if (f.type == cmdConfigSet) config[key] = p.getInt32(2, le);
        final b = ByteData(7)
          ..setUint8(0, stOk)
          ..setUint16(1, key, le)
          ..setInt32(3, config[key]!, le);
        return b.buffer.asUint8List();
      case cmdList:
        final after = p.getUint32(0, le);
        final max = p.getUint8(4);
        final list = recordings.where((r) => !r.synced && !r.open && r.recId > after).take(max).toList();
        final b = ByteData(2 + list.length * ListEntry.size)
          ..setUint8(0, stOk)
          ..setUint8(1, list.length);
        for (var i = 0; i < list.length; i++) {
          final r = list[i];
          final o = 2 + i * ListEntry.size;
          b
            ..setUint32(o, r.recId, le)
            ..setUint32(o + 4, r.data.length, le)
            ..setUint32(o + 8, r.frames, le)
            ..setUint32(o + 12, r.bootId, le)
            ..setUint32(o + 16, r.rtcMs, le)
            ..setUint32(o + 20, r.unixS, le)
            ..setUint8(o + 24, r.codec)
            ..setUint8(o + 25, r.timeFlags)
            ..setUint16(o + 26, 312, le)
            ..setUint16(o + 28, 1, le)
            ..setUint16(o + 30, r.noteOff, le);
        }
        return b.buffer.asUint8List();
      case cmdRead:
        final id = p.getUint32(0, le);
        final off = p.getUint32(4, le);
        final len = p.getUint16(8, le);
        final r = recordings.where((r) => r.recId == id && !r.synced).firstOrNull;
        if (r == null) return Uint8List.fromList([stNotFound]);
        readOffsets.add(off);
        final end = (off + len).clamp(0, r.data.length);
        final chunk = off >= r.data.length ? Uint8List(0) : r.data.sublist(off, end);
        final b = BytesBuilder()
          ..addByte(stOk)
          ..add(
            (ByteData(8)
                  ..setUint32(0, id, le)
                  ..setUint32(4, off, le))
                .buffer
                .asUint8List(),
          )
          ..add(chunk);
        return b.toBytes();
      case cmdCommit:
        final id = p.getUint32(0, le);
        final crc = p.getUint32(4, le);
        commits.add(id);
        final r = recordings.where((r) => r.recId == id && !r.synced).firstOrNull;
        if (r == null) return Uint8List.fromList([stNotFound]);
        if (corruptCommit || crc32(r.data) != crc) return Uint8List.fromList([stCrcMismatch]);
        r.synced = true;
        return Uint8List.fromList([stOk]);
      case cmdBatteryFull:
        batteryPct = 100;
        return Uint8List.fromList([stOk, 100]);
      case cmdUnpair:
        unpaired = true;
        return Uint8List.fromList([stOk]);
      case cmdNoteClose:
        if (!supportsNoteClose) return Uint8List.fromList([stUnknownCmd]);
        noteCloseCalls++;
        for (final x in recordings) {
          x.open = false;
        }
        return Uint8List.fromList([stOk]);
      case cmdOtaBegin:
        final size = p.getUint32(0, le);
        final sha = Uint8List.fromList(f.payload.sublist(4, 36));
        if (size != otaSize || !_eq(sha, otaSha)) {
          otaSize = size;
          otaSha = sha;
          otaImage.clear();
        }
        otaBegins.add(otaImage.length);
        return (ByteData(5)
              ..setUint8(0, stOk)
              ..setUint32(1, otaImage.length, le))
            .buffer
            .asUint8List();
      case cmdOtaData:
        final off = p.getUint32(0, le);
        final ok = off == otaImage.length;
        if (ok) otaImage.add(otaCorrupt ? f.payload.sublist(4).map((b) => b ^ 1).toList() : f.payload.sublist(4));
        return (ByteData(5)
              ..setUint8(0, ok ? stOk : stBadArg)
              ..setUint32(1, otaImage.length, le))
            .buffer
            .asUint8List();
      case cmdOtaEnd:
        otaEnded = otaImage.length == otaSize && _eq(sha256.convert(otaImage.toBytes()).bytes, otaSha);
        if (otaEnded && restartAfterOta) {
          Future<void>.delayed(const Duration(milliseconds: 20), dropConnection); // Neustart
        }
        return Uint8List.fromList([otaEnded ? stOk : stCrcMismatch]);
      case cmdDiscard:
        final id = p.getUint32(0, le);
        final n = recordings.length;
        recordings.removeWhere((r) => r.recId == id);
        return Uint8List.fromList([recordings.length < n ? stOk : stNotFound]);
      default:
        return Uint8List.fromList([stUnknownCmd]);
    }
  }
}
