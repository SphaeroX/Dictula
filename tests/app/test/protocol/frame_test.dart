// Protokoll v1 gegen die gemeinsamen Testvektoren (tests/vectors/protocol/frames.json),
// dieselben Bytes prüfen C (test_proto.c) und Python (test_proto.py).
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/protocol/crc32.dart';
import 'package:dictula/protocol/frame.dart';
import 'package:dictula/protocol/messages.dart';
import 'package:flutter_test/flutter_test.dart';

Uint8List hex(String s) =>
    Uint8List.fromList([for (var i = 0; i < s.length; i += 2) int.parse(s.substring(i, i + 2), radix: 16)]);

void main() {
  final v = jsonDecode(File('../vectors/protocol/frames.json').readAsStringSync()) as Map<String, dynamic>;
  final cases = (v['cases'] as List).cast<Map<String, dynamic>>();

  test('crc32 wie zlib', () {
    expect(crc32(ascii.encode('123456789')), 0xCBF43926);
  });

  group('gültige Rahmen', () {
    for (final c in cases.where((c) => c['valid'] == true)) {
      test('${c['name']} kodieren', () {
        expect(encodeFrame(c['type'] as int, c['seq'] as int, hex(c['payload'] as String)), hex(c['bytes'] as String));
      });
      test('${c['name']} parsen', () {
        final frames = FrameParser().feed(hex(c['bytes'] as String)).toList();
        expect(frames, hasLength(1));
        expect(frames.single.type, c['type']);
        expect(frames.single.seq, c['seq']);
        expect(frames.single.payload, hex(c['payload'] as String));
      });
    }
  });

  group('ungültige Rahmen werden verworfen', () {
    for (final c in cases.where((c) => c['valid'] == false)) {
      test('${c['name']}', () {
        final p = FrameParser();
        expect(p.feed(hex(c['bytes'] as String)).toList(), isEmpty);
      });
    }
  });

  test('Bytestrom mit Logtext und Störbytes, byteweise gefüttert', () {
    final s = v['stream'] as Map<String, dynamic>;
    final want = (s['frames'] as List).cast<Map<String, dynamic>>();
    final p = FrameParser();
    final got = <Frame>[];
    for (final b in hex(s['bytes'] as String)) {
      got.addAll(p.feed(Uint8List.fromList([b])));
    }
    expect(got, hasLength(want.length));
    for (var i = 0; i < want.length; i++) {
      expect(got[i].type, want[i]['type']);
      expect(got[i].seq, want[i]['seq']);
      expect(got[i].payload, hex(want[i]['payload'] as String));
    }
  });

  test('HELLO-Antwort', () {
    final h = v['hello'] as Map<String, dynamic>;
    final f = h['fields'] as Map<String, dynamic>;
    final r = Hello.fromPayload(hex(h['bytes'] as String));
    expect(
      [r.proto, r.fw, r.bootId, r.rtcMs, r.timeState, r.codec, r.maxPayload],
      [f['proto'], f['fw'], f['boot_id'], f['rtc_ms'], f['time_state'], f['codec'], f['max_payload']],
    );
  });

  test('STATUS-Antwort', () {
    final h = v['status'] as Map<String, dynamic>;
    final f = h['fields'] as Map<String, dynamic>;
    final r = DeviceStatus.fromPayload(hex(h['bytes'] as String));
    expect(
      [
        r.sectorsTotal, r.sectorsUsed, r.sectorsFree, r.recs, r.recording, //
        r.batteryPct, r.uptimeS, r.flags, r.sleepMode,
      ],
      [
        f['sectors_total'], f['sectors_used'], f['sectors_free'], f['recs'], f['recording'], //
        f['battery_pct'], f['uptime_s'], f['flags'], f['sleep_mode'],
      ],
    );
    expect(r.imuFallback, isTrue);
    expect(r.batteryLow, isFalse);
    expect(r.timeSynced, isTrue);
    expect(r.batteryKnown, isFalse);
  });

  test('LIST-Einträge', () {
    for (final e in (v['list_entries'] as List).cast<Map<String, dynamic>>()) {
      final f = e['fields'] as Map<String, dynamic>;
      final r = ListEntry.fromBytes(hex(e['bytes'] as String), 0);
      expect(
        [r.recId, r.bytes, r.frames, r.bootId, r.rtcMs, r.unixS, r.codec, r.timeFlags, r.preskip, r.chunks],
        [
          f['rec_id'], f['bytes'], f['frames'], f['boot_id'], f['rtc_ms'], //
          f['unix_s'], f['codec'], f['time_flags'], f['preskip'], f['chunks'],
        ],
      );
    }
  });

  test('Anfrage-Nutzdaten', () {
    Uint8List payloadOf(String name) => hex(cases.firstWhere((c) => c['name'] == name)['payload'] as String);
    expect(setTimePayload(1796241600123), payloadOf('set_time_req'));
    expect(listPayload(0, 16), payloadOf('list_req'));
    expect(readPayload(7, 2048, 2048), payloadOf('read_req'));
    expect(commitPayload(7, 0xCBF43926), payloadOf('commit_req'));
    expect(discardPayload(12), payloadOf('discard_req'));
    expect(configSetPayload(1, 1500), payloadOf('config_set_req'));
  });

  test('CONFIG-Rahmen und Antworten', () {
    for (final c in (v['config'] as List).cast<Map<String, dynamic>>()) {
      final req = FrameParser().feed(hex(c['request'] as String)).single;
      expect(req.payload, configSetPayload(c['key'] as int, c['value'] as int));
      final rsp = FrameParser().feed(hex(c['response'] as String)).single;
      final r = ConfigResult.fromPayload(rsp.payload);
      expect(r.status, c['status']);
      if (c['status'] == 0) {
        expect(r.key, c['key']);
        expect(r.value, c['stored']);
      }
    }
  });

  test('OTA-Nutzdaten (Task_19)', () {
    Uint8List payloadOf(String name) => hex(cases.firstWhere((c) => c['name'] == name)['payload'] as String);
    final sha = payloadOf('ota_begin_req').sublist(4); // sha256("dictula") aus dem Vektor
    expect(otaBeginPayload(1000000, sha), payloadOf('ota_begin_req'));
    expect(otaDataPayload(8192, Uint8List.fromList(List.generate(16, (i) => i))), payloadOf('ota_data_req'));
    expect(OtaOffset.fromPayload(payloadOf('ota_begin_resume_resp')).offset, 8192);
    final bad = OtaOffset.fromPayload(payloadOf('ota_data_bad_offset_resp'));
    expect([bad.status, bad.offset], [stBadArg, 8208]);
    expect([cmdOtaBegin, cmdOtaData, cmdOtaEnd, cmdOtaAbort], [0x10, 0x11, 0x12, 0x13]);
  });

  test('Wartungsbefehle (Task_16)', () {
    final req = cases.firstWhere((c) => c['name'] == 'battery_full_req');
    expect(req['type'], cmdBatteryFull);
    expect(cases.firstWhere((c) => c['name'] == 'unpair_req')['type'], cmdUnpair);
    final rsp = hex(cases.firstWhere((c) => c['name'] == 'battery_full_resp')['payload'] as String);
    expect(BatteryFull.fromPayload(rsp).percent, 100);
  });

  test('zu lange Nutzdaten werden abgelehnt', () {
    expect(() => encodeFrame(cmdStatus, 1, Uint8List(maxPayload + 1)), throwsArgumentError);
  });

  test('LIST-Eintrag mit note_off (Task_26)', () {
    final e = (v['list_entries'] as List).cast<Map<String, dynamic>>()[2];
    final r = ListEntry.fromBytes(hex(e['bytes'] as String), 0);
    expect(r.noteOff, (e['fields'] as Map)['note_off']);
    expect(r.noteId, 18);
    expect(cfgNoteTimeoutMin, 6);
  });
}
