// Task_24: Weckereignis (Gerät wird sichtbar) → verbinden, Sync, Erkennung, Assistent, Upload.
import 'dart:io';
import 'dart:typed_data';

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/pipeline/pipeline.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:dictula/transcribe/transcription_controller.dart';
import 'package:dictula/transcribe/transcription_queue.dart';
import 'package:dictula/wake/wake_coordinator.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';
import '../support/fake_wake_source.dart';

class LogEngine implements SpeechEngine {
  LogEngine(this.log);
  final List<String> log;
  @override
  String get modelName => 'fake';
  @override
  Future<String> transcribe(Recording r, String path) async {
    log.add('tr');
    return 'Hallo';
  }
}

class CountGuard implements BackgroundGuard {
  int starts = 0, stops = 0;
  @override
  Future<void> start() async => starts++;
  @override
  Future<void> stop() async => stops++;
}

List<List<int>> packets(int n) => [
  for (var i = 0; i < n; i++) [0x78, for (var k = 0; k < 40; k++) (i + k) & 0xFF],
];

class Rig {
  Rig(this.c, this.conn, this.sync, this.tr, this.src, this.guard, this.coord, this.log);
  final FakeCentral c;
  final DeviceConnection conn;
  final SyncController sync;
  final TranscriptionController tr;
  final FakeWakeSource src;
  final CountGuard guard;
  final WakeCoordinator coord;
  final List<String> log;
}

void main() {
  late Directory dir;
  setUp(() {
    SharedPreferences.setMockInitialValues({});
    dir = Directory.systemTemp.createTempSync('dictula_wake_');
  });
  tearDown(() => dir.deleteSync(recursive: true));

  Future<Rig> make({
    bool enabled = true,
    bool paired = true,
    bool ui = false,
    bool withAssistant = true,
    int recordings = 1,
  }) async {
    final c = FakeCentral();
    if (paired) {
      c.bonded.add('AA:BB');
      await DeviceRegistry().save('AA:BB', 'Dictula-4892');
    }
    for (var i = 0; i < recordings; i++) {
      c.devices['AA:BB']!.addRecording(packets(10));
    }
    final conn = DeviceConnection(
      c,
      DeviceRegistry(),
      timeout: const Duration(milliseconds: 150),
      retryInterval: const Duration(milliseconds: 30),
    );
    final store = RecordingStore(dir);
    final guard = CountGuard();
    final sync = SyncController(conn, store, guard: guard);
    final log = <String>[];
    final tr = TranscriptionController(store, LogEngine(log), modelReadyCheck: () async => true);
    final pipeline = Pipeline(
      sync: sync,
      transcription: tr,
      assist: withAssistant ? () async => log.add('ki') : null,
      upload: () async => log.add('up'),
    );
    pipeline.attach();
    await sync.init();
    await tr.init();
    final src = FakeWakeSource();
    final coord = WakeCoordinator(
      source: src,
      enabled: () async => enabled,
      connection: conn,
      sync: sync,
      pipeline: pipeline,
      guard: guard,
      uiVisible: () => ui,
      retryDelay: Duration.zero,
    );
    return Rig(c, conn, sync, tr, src, guard, coord, log);
  }

  test('Einstellung aus: nichts passiert', () async {
    final r = await make(enabled: false);
    await r.coord.handleWake();
    expect(r.c.connectCalls, 0);
    expect(r.sync.completedRuns, 0);
    expect(r.guard.starts, 0);
    expect(r.src.doneCalls, 1); // Engine darf freigegeben werden
    r.conn.dispose();
  });

  test('Einstellung an: verbindet, genau ein Sync ohne Notiz-Abschluss', () async {
    final r = await make();
    await r.coord.handleWake();
    expect(r.sync.completedRuns, 1);
    expect(r.sync.recordings, hasLength(1));
    expect(r.c.devices['AA:BB']!.noteCloseCalls, 0);
    r.conn.dispose();
  });

  test('nach dem Sync: Erkennung, dann Assistent, dann Upload', () async {
    final r = await make();
    await r.coord.handleWake();
    expect(r.log, ['tr', 'ki', 'up']);
    r.conn.dispose();
  });

  test('ohne Assistent folgt der Upload direkt auf die Erkennung', () async {
    final r = await make(withAssistant: false);
    await r.coord.handleWake();
    expect(r.log.first, 'tr');
    expect(r.log, contains('up'));
    expect(r.log, isNot(contains('ki')));
    r.conn.dispose();
  });

  test('ohne Oberfläche: danach getrennt, kein neuer Versuch, done einmal, Guard ausgeglichen', () async {
    final r = await make();
    await r.coord.handleWake();
    expect(r.conn.state, LinkState.disconnected);
    final calls = r.c.connectCalls;
    await Future<void>.delayed(const Duration(milliseconds: 100));
    expect(r.c.connectCalls, calls);
    expect(r.src.doneCalls, 1);
    expect(r.guard.starts, greaterThan(0));
    expect(r.guard.starts, r.guard.stops);
    r.conn.dispose();
  });

  test('mit Oberfläche: Verbindung bleibt; done meldet nur das Ende (Android behält die Engine)', () async {
    final r = await make(ui: true);
    await r.coord.handleWake();
    expect(r.log, ['tr', 'ki', 'up']);
    expect(r.conn.state, LinkState.connected);
    expect(r.src.doneCalls, 1);
    r.conn.dispose();
  });

  test('Gerät nicht erreichbar: 3 Versuche, kein Sync, offene Erkennung und Upload laufen trotzdem', () async {
    final r = await make(recordings: 0);
    await r.sync.store.save(
      Recording(
        recId: 7,
        file: 'dictula_r000007.opus',
        bootId: 1,
        rtcMs: 0,
        unixS: 1796285640,
        time: 'synced',
        codec: 'opus',
        frames: 50,
        durationS: 1,
        bytes: 10,
        crc32: 0,
        syncedAtMs: 0,
      ),
      Uint8List(4),
    );
    r.c.advertising = false;
    await r.coord.handleWake();
    expect(r.c.connectCalls, 3);
    expect(r.sync.completedRuns, 0);
    expect(r.log, ['tr', 'ki', 'up']);
    expect(r.src.doneCalls, 1);
    await Future<void>.delayed(const Duration(milliseconds: 100));
    expect(r.c.connectCalls, 3);
    r.conn.dispose();
  });

  test('zweites Weckereignis während der Kette: kein zweiter Lauf', () async {
    final r = await make();
    final a = r.coord.handleWake();
    final b = r.coord.handleWake();
    await Future.wait([a, b]);
    expect(r.sync.completedRuns, 1);
    expect(r.log.where((e) => e == 'up'), hasLength(1));
    expect(r.src.doneCalls, 1);
    r.conn.dispose();
  });

  test('kein gekoppeltes Gerät: nichts, done', () async {
    final r = await make(paired: false);
    await r.coord.handleWake();
    expect(r.c.connectCalls, 0);
    expect(r.sync.completedRuns, 0);
    expect(r.src.doneCalls, 1);
    r.conn.dispose();
  });

  test('Sync bricht mitten im Lesen ab: Kette endet sauber', () async {
    final r = await make(recordings: 2);
    r.c.devices['AA:BB']!.dropAfterReads = 1;
    await r.coord.handleWake();
    expect(r.src.doneCalls, 1);
    expect(r.guard.starts, r.guard.stops);
    r.conn.dispose();
  });

  test('Ereignis von vor dem Start von Dart wird abgeholt und abgearbeitet', () async {
    final r = await make();
    r.src.pending = true;
    r.coord.start();
    for (var i = 0; i < 200 && r.src.doneCalls == 0; i++) {
      await Future<void>.delayed(const Duration(milliseconds: 10));
    }
    expect(r.sync.completedRuns, 1);
    expect(r.src.doneCalls, 1);
    r.conn.dispose();
  });

  test('Ereignis aus dem Strom startet die Kette', () async {
    final r = await make();
    r.coord.start();
    r.src.fire();
    for (var i = 0; i < 200 && r.src.doneCalls == 0; i++) {
      await Future<void>.delayed(const Duration(milliseconds: 10));
    }
    expect(r.log, ['tr', 'ki', 'up']);
    r.conn.dispose();
  });
}
