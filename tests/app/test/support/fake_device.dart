// Simuliertes Dictula hinter einem ByteLink: setzt Anfragen aus beliebig gestückelten
// Writes zusammen und antwortet in Notifications <= maxWrite (wie die Firmware über BLE).
import 'dart:async';
import 'dart:typed_data';

import 'package:dictula/ble/link.dart';
import 'package:dictula/protocol/frame.dart';
import 'package:dictula/protocol/messages.dart';

class FakeRecording {
  FakeRecording(this.recId, this.data, {this.unixS = 0, this.timeFlags = 0, this.codec = 0});
  final int recId;
  final Uint8List data;
  final int unixS, timeFlags, codec;
  bool synced = false;
}

class FakeDevice implements ByteLink {
  FakeDevice({this.maxWrite = 244, this.bootId = 3});

  @override
  final int maxWrite;
  final int bootId;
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
  final List<FakeRecording> recordings = [];
  final Map<int, int> config = {1: 1000, 2: 0, 3: 1, 4: 0, 5: 60};

  /// Antworten auf die nächsten n Befehle verschlucken (verlorene Notification).
  int dropNext = 0;

  /// Antworten in umgekehrter Reihenfolge zurückhalten, bis so viele gesammelt sind.
  int reorderBatch = 0;
  final List<Uint8List> _held = [];

  /// Gerät antwortet überhaupt nicht.
  bool mute = false;

  @override
  Stream<Uint8List> get incoming => _rx.stream;

  @override
  Future<void> write(Uint8List data) async {
    if (closed) throw StateError('Link geschlossen');
    writeSizes.add(data.length);
    for (final f in _parser.feed(data).toList()) {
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
    }
  }

  void _send(Uint8List frame) {
    scheduleMicrotask(() {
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
    closed = true;
    _rx.close();
  }

  Uint8List _handle(Frame f) {
    final p = ByteData.sublistView(f.payload);
    const le = Endian.little;
    switch (f.type) {
      case cmdHello:
        final b = ByteData(18)
          ..setUint8(0, stOk)
          ..setUint8(1, 1)
          ..setUint32(2, 8, le)
          ..setUint32(6, bootId, le)
          ..setUint32(10, 123456, le)
          ..setUint8(14, timeState)
          ..setUint8(15, 0)
          ..setUint16(16, 4096, le);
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
          ..setUint8(15, timeState == 2 ? 0x04 : 0)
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
      default:
        return Uint8List.fromList([stUnknownCmd]);
    }
  }
}
