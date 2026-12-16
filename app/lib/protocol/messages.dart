/// Befehle und Nutzdaten des Sync-Protokolls v1 (docs/protocol.md, Abschnitt Befehle).
library;

import 'dart:typed_data';

const int cmdHello = 0x01;
const int cmdSetTime = 0x02;
const int cmdStatus = 0x03;
const int cmdList = 0x04;
const int cmdRead = 0x05;
const int cmdCommit = 0x06;
const int cmdDiscard = 0x07;
const int cmdConfigGet = 0x08;
const int cmdConfigSet = 0x09;
const int cmdBatteryFull = 0x0A;
const int cmdUnpair = 0x0B;

/// Task_26: offene Notiz abschließen (manueller Sync). BUSY = Segment wird noch aufgenommen.
const int cmdNoteClose = 0x0C;
const int cmdOtaBegin = 0x10;
const int cmdOtaData = 0x11;
const int cmdOtaEnd = 0x12;
const int cmdOtaAbort = 0x13;

const int stOk = 0;
const int stUnknownCmd = 1;
const int stBadArg = 2;
const int stNotFound = 3;
const int stCrcMismatch = 4;
const int stBusy = 5;
const int stIoError = 6;
const int stUnsupported = 7;

const Map<int, String> statusNames = {
  0: 'OK',
  1: 'UNKNOWN_CMD',
  2: 'BAD_ARG',
  3: 'NOT_FOUND',
  4: 'CRC_MISMATCH',
  5: 'BUSY',
  6: 'IO_ERROR',
  7: 'UNSUPPORTED',
};

/// CONFIG-Schlüssel (docs/protocol.md, Konfiguration).
const int cfgHoldMs = 1;
const int cfgSleepMode = 2;
const int cfgImuWakeThreshold = 3;
const int cfgImuWakeSource = 4;
const int cfgAwakeWindowS = 5;

/// Task_26: offene Notiz nach n Minuten automatisch abschließen (1–60).
const int cfgNoteTimeoutMin = 6;

/// Task_35: Opus-Bitrate in kbps (16, 24, 32).
const int cfgOpusKbps = 7;

ByteData _bd(Uint8List b) => ByteData.sublistView(b);
const _le = Endian.little;

Uint8List setTimePayload(int unixMs) {
  final b = Uint8List(8);
  _bd(b).setUint64(0, unixMs, _le);
  return b;
}

Uint8List listPayload(int afterId, int max) {
  final b = Uint8List(5);
  _bd(b)
    ..setUint32(0, afterId, _le)
    ..setUint8(4, max);
  return b;
}

Uint8List readPayload(int recId, int offset, int length) {
  final b = Uint8List(10);
  _bd(b)
    ..setUint32(0, recId, _le)
    ..setUint32(4, offset, _le)
    ..setUint16(8, length, _le);
  return b;
}

Uint8List commitPayload(int recId, int crc) {
  final b = Uint8List(8);
  _bd(b)
    ..setUint32(0, recId, _le)
    ..setUint32(4, crc, _le);
  return b;
}

Uint8List discardPayload(int recId) {
  final b = Uint8List(4);
  _bd(b).setUint32(0, recId, _le);
  return b;
}

Uint8List configGetPayload(int key) {
  final b = Uint8List(2);
  _bd(b).setUint16(0, key, _le);
  return b;
}

Uint8List configSetPayload(int key, int value) {
  final b = Uint8List(6);
  _bd(b)
    ..setUint16(0, key, _le)
    ..setInt32(2, value, _le);
  return b;
}

Uint8List otaBeginPayload(int size, Uint8List sha256) {
  if (sha256.length != 32) throw ArgumentError.value(sha256.length, 'sha256', 'muss 32 Byte lang sein');
  final b = Uint8List(36);
  _bd(b).setUint32(0, size, _le);
  b.setAll(4, sha256);
  return b;
}

Uint8List otaDataPayload(int offset, Uint8List data) {
  final b = Uint8List(4 + data.length);
  _bd(b).setUint32(0, offset, _le);
  b.setAll(4, data);
  return b;
}

/// Antwort auf OTA_BEGIN (Startoffset) bzw. OTA_DATA (nächster erwarteter Offset, auch bei Fehler).
class OtaOffset {
  OtaOffset.fromPayload(Uint8List p) : status = p[0], offset = p.length >= 5 ? _bd(p).getUint32(1, _le) : 0;
  final int status, offset;
}

class BatteryFull {
  BatteryFull.fromPayload(Uint8List p) : status = p[0], percent = p.length >= 2 ? p[1] : 0;
  final int status, percent;
}

class Hello {
  Hello.fromPayload(Uint8List p)
    : proto = p[1],
      fw = _bd(p).getUint32(2, _le),
      bootId = _bd(p).getUint32(6, _le),
      rtcMs = _bd(p).getUint32(10, _le),
      timeState = p[14],
      codec = p[15],
      maxPayload = _bd(p).getUint16(16, _le),
      hw = p.length > 18 ? p[18] : hwV1;

  /// Task_35: Hardware-Version; ältere Firmware schickt sie nicht (dann V1).
  static const hwV1 = 0, hwV2 = 1;

  final int proto, fw, bootId, rtcMs, timeState, codec, maxPayload, hw;
  bool get isV2 => hw == hwV2;
}

class DeviceStatus {
  DeviceStatus.fromPayload(Uint8List p)
    : sectorsTotal = _bd(p).getUint16(1, _le),
      sectorsUsed = _bd(p).getUint16(3, _le),
      sectorsFree = _bd(p).getUint16(5, _le),
      recs = _bd(p).getUint16(7, _le),
      recording = p[9],
      batteryPct = p[10],
      uptimeS = _bd(p).getUint32(11, _le),
      flags = p[15],
      sleepMode = p[16];

  final int sectorsTotal, sectorsUsed, sectorsFree, recs, recording;
  final int batteryPct, uptimeS, flags, sleepMode;

  bool get imuFallback => flags & 0x01 != 0;
  bool get batteryLow => flags & 0x02 != 0;
  bool get timeSynced => flags & 0x04 != 0;

  /// Task_26: Notiz offen, ihre Segmente kommen erst nach dem Abschluss in LIST.
  bool get noteOpen => flags & 0x08 != 0;

  /// Task_35: Hardware V2 lädt am USB.
  bool get charging => flags & 0x10 != 0;
  bool get batteryKnown => batteryPct != 255;
}

class ListEntry {
  ListEntry.fromBytes(Uint8List b, int o)
    : recId = _bd(b).getUint32(o, _le),
      bytes = _bd(b).getUint32(o + 4, _le),
      frames = _bd(b).getUint32(o + 8, _le),
      bootId = _bd(b).getUint32(o + 12, _le),
      rtcMs = _bd(b).getUint32(o + 16, _le),
      unixS = _bd(b).getUint32(o + 20, _le),
      codec = b[o + 24],
      timeFlags = b[o + 25],
      preskip = _bd(b).getUint16(o + 26, _le),
      chunks = _bd(b).getUint16(o + 28, _le),
      noteOff = _bd(b).getUint16(o + 30, _le);

  static const int size = 32;

  final int recId, bytes, frames, bootId, rtcMs, unixS;
  final int codec, timeFlags, preskip, chunks;

  /// Task_26: Abstand zum ersten Segment der Notiz (0 = erstes oder einziges Segment).
  final int noteOff;

  /// Notiz, zu der dieses Segment gehört (rec_id ihres ersten Segments).
  int get noteId => recId - noteOff;
}

class ConfigResult {
  ConfigResult.fromPayload(Uint8List p)
    : status = p[0],
      key = p.length >= 7 ? _bd(p).getUint16(1, _le) : 0,
      value = p.length >= 7 ? _bd(p).getInt32(3, _le) : 0;

  final int status, key, value;
}
