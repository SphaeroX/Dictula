// Rendert Screens als PNG (390×844, hell/dunkel) mit echter Roboto- und Icon-Schrift für den
// Abgleich mit den abgenommenen Entwürfen. Nur mit DICTULA_SCREENSHOTS=<Zielordner>:
//   DICTULA_SCREENSHOTS=build/screenshots flutter test test/ui/screenshots_test.dart
import 'dart:io';
import 'dart:ui' as ui;

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/protocol/messages.dart';
import 'package:dictula/storage/recording_store.dart';
import 'package:dictula/sync/sync_controller.dart';
import 'package:dictula/ui/home/home_screen.dart';
import 'package:dictula/settings/device_settings.dart';
import 'package:dictula/ui/settings/device_settings_screen.dart';
import 'package:dictula/ui/detail/detail_screen.dart';
import 'package:dictula/player/player_controller.dart';

import '../support/fake_audio.dart';

import 'package:dictula/ui/pairing/pairing_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';

import 'dart:typed_data';

import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

import '../support/fake_central.dart';

final String? outDir = Platform.environment['DICTULA_SCREENSHOTS'];

Future<void> loadFonts() async {
  final flutterRoot = File(Platform.resolvedExecutable).parent.parent.parent.parent.parent.parent.path;
  final dir = '$flutterRoot/bin/cache/artifacts/material_fonts';
  Future<ByteData> f(String n) async => ByteData.sublistView(await File('$dir/$n').readAsBytes());
  final roboto = FontLoader('Roboto');
  for (final n in ['roboto-regular.ttf', 'roboto-medium.ttf', 'roboto-light.ttf', 'roboto-bold.ttf']) {
    roboto.addFont(f(n));
  }
  await roboto.load();
  await (FontLoader('MaterialIcons')..addFont(f('materialicons-regular.otf'))).load();
}

void main() {
  setUpAll(() async {
    if (outDir != null) await loadFonts();
  });
  setUp(() => SharedPreferences.setMockInitialValues({}));

  Future<void> shoot(WidgetTester t, String name) async {
    final ro = t.firstRenderObject<RenderRepaintBoundary>(find.byKey(const Key('shot')));
    final img = await t.runAsync(() async {
      final i = await ro.toImage(pixelRatio: 2);
      return i.toByteData(format: ui.ImageByteFormat.png);
    });
    Directory(outDir!).createSync(recursive: true);
    File('$outDir/$name.png').writeAsBytesSync(img!.buffer.asUint8List());
  }

  Future<void> settle(WidgetTester t) async {
    for (var i = 0; i < 10; i++) {
      await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
      await t.pump(const Duration(milliseconds: 100));
    }
  }

  for (final dark in [false, true]) {
    final mode = dark ? 'dunkel' : 'hell';
    testWidgets('Screenshots Einrichtung ($mode)', (t) async {
      t.view.physicalSize = const Size(390, 844) * 2;
      t.view.devicePixelRatio = 2;
      addTearDown(t.view.reset);
      final c = FakeCentral();
      final conn = DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 200));
      await t.pumpWidget(
        RepaintBoundary(
          key: const Key('shot'),
          child: MaterialApp(
            debugShowCheckedModeBanner: false,
            theme: dark ? DictulaTheme.dark() : DictulaTheme.light(),
            home: PairingScreen(central: c, connection: conn, onDone: () {}),
          ),
        ),
      );
      await settle(t);
      await shoot(t, 'pairing_1_geste_$mode');
      await t.tap(find.text('Gerät suchen'));
      await settle(t);
      await shoot(t, 'pairing_2_gefunden_$mode');
      await t.tap(find.text('Dictula-4892'));
      await settle(t);
      await shoot(t, 'pairing_3_fertig_$mode');
      conn.dispose();

      final c2 = FakeCentral()..pairingWindowOpen = false;
      final conn2 = DeviceConnection(c2, DeviceRegistry(), timeout: const Duration(milliseconds: 200));
      await t.pumpWidget(
        RepaintBoundary(
          key: const Key('shot'),
          child: MaterialApp(
            debugShowCheckedModeBanner: false,
            theme: dark ? DictulaTheme.dark() : DictulaTheme.light(),
            home: PairingScreen(key: const Key('p2'), central: c2, connection: conn2, onDone: () {}),
          ),
        ),
      );
      await settle(t);
      await t.tap(find.text('Gerät suchen'));
      await settle(t);
      await t.tap(find.text('Dictula-4892'));
      await settle(t);
      await shoot(t, 'pairing_4_fehler_$mode');

      await t.pumpWidget(
        RepaintBoundary(
          key: const Key('shot'),
          child: MaterialApp(
            debugShowCheckedModeBanner: false,
            theme: dark ? DictulaTheme.dark() : DictulaTheme.light(),
            home: HomeScreen(connection: conn2, onPair: () {}),
          ),
        ),
      );
      await settle(t);
      await shoot(t, 'home_leer_$mode');
      conn2.dispose();
    }, skip: outDir == null);
  }

  for (final dark in [false, true]) {
    final mode = dark ? 'dunkel' : 'hell';
    testWidgets('Screenshots Aufnahmeliste ($mode)', (t) async {
      t.view.physicalSize = const Size(390, 844) * 2;
      t.view.devicePixelRatio = 2;
      addTearDown(t.view.reset);
      final dir = Directory.systemTemp.createTempSync('dictula_shot_');
      addTearDown(() => dir.deleteSync(recursive: true));
      final now = DateTime(2026, 12, 3, 9, 5);
      int at(DateTime d) => d.millisecondsSinceEpoch ~/ 1000;
      List<List<int>> pk(int n) => [for (var i = 0; i < n; i++) List.filled(40, i & 0xFF)];
      final c = FakeCentral()..bonded.add('AA:BB');
      await t.runAsync(() => DeviceRegistry().save('AA:BB', 'Dictula-4892'));
      c.devices['AA:BB']!
        ..addRecording(pk(4550), unixS: at(DateTime(2026, 12, 2, 17, 40)), timeFlags: 2)
        ..addRecording(pk(27100), unixS: at(DateTime(2026, 12, 2, 18, 3)), timeFlags: 2)
        ..addRecording(pk(6700), unixS: at(DateTime(2026, 12, 3, 8, 14)), timeFlags: 2);
      final conn = DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 300));
      final s = SyncController(conn, RecordingStore(dir));
      await t.runAsync(s.init);
      Widget app() => RepaintBoundary(
        key: const Key('shot'),
        child: MaterialApp(
          debugShowCheckedModeBanner: false,
          theme: dark ? DictulaTheme.dark() : DictulaTheme.light(),
          home: HomeScreen(connection: conn, sync: s, onPair: () {}, now: () => now),
        ),
      );
      await t.pumpWidget(app());
      await t.runAsync(conn.start);
      for (var i = 0; i < 40 && s.lastResult == null; i++) {
        await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 30)));
        await t.pump(const Duration(milliseconds: 50));
      }
      await t.pump(const Duration(seconds: 5)); // Snackbar weg
      await t.pump(const Duration(seconds: 1));
      await shoot(t, 'liste_synchronisiert_$mode');

      // Sync-Zustand nachstellen: eine Aufnahme wird geholt, eine liegt noch auf dem Gerät
      Uint8List entry(int id, DateTime d, int frames) {
        final b = ByteData(ListEntry.size)
          ..setUint32(0, id, Endian.little)
          ..setUint32(4, frames * 42, Endian.little)
          ..setUint32(8, frames, Endian.little)
          ..setUint32(20, at(d), Endian.little)
          ..setUint8(25, 2);
        return b.buffer.asUint8List();
      }

      s
        ..deviceEntries = [
          ListEntry.fromBytes(entry(10, DateTime(2026, 12, 3, 7, 52), 1900), 0),
          ListEntry.fromBytes(entry(11, DateTime(2026, 11, 30, 21, 12), 16000), 0),
        ]
        ..state = SyncState.syncing
        ..syncStarted = DateTime.now().subtract(const Duration(seconds: 20))
        ..progress = const SyncProgress(index: 1, total: 2, bytesDone: 40000, bytesTotal: 752000, recId: 10);
      s.notifyListeners();
      await t.pump(const Duration(milliseconds: 100));
      await shoot(t, 'liste_sync_laeuft_$mode');

      conn.dispose();
      s.dispose();
    }, skip: outDir == null);
  }

  for (final dark in [false, true]) {
    final mode = dark ? 'dunkel' : 'hell';
    testWidgets('Screenshots Detail ($mode)', (t) async {
      t.view.physicalSize = const Size(390, 844) * 2;
      t.view.devicePixelRatio = 2;
      addTearDown(t.view.reset);
      final start = DateTime(2026, 12, 3, 8, 14);
      final r = Recording(
        recId: 7,
        file: 'x.opus',
        bootId: 3,
        rtcMs: 0,
        unixS: start.millisecondsSinceEpoch ~/ 1000,
        time: 'synced',
        codec: 'opus',
        frames: 6700,
        durationS: 134,
        bytes: 319488,
        crc32: 0,
        syncedAtMs: 0,
      );
      final b = FakeAudioBackend();
      await t.pumpWidget(
        RepaintBoundary(
          key: const Key('shot'),
          child: MaterialApp(
            debugShowCheckedModeBanner: false,
            theme: dark ? DictulaTheme.dark() : DictulaTheme.light(),
            home: DetailScreen(
              recording: r,
              path: '/x.opus',
              player: PlayerController(b),
              now: () => DateTime(2026, 12, 3, 9),
              onShare: () async {},
              onDelete: () async {},
            ),
          ),
        ),
      );
      await t.pump();
      await t.tap(find.byTooltip('Abspielen'));
      b.advance(const Duration(seconds: 47));
      await t.pump(const Duration(milliseconds: 100));
      await shoot(t, 'detail_$mode');
      await t.tap(find.text('Löschen'));
      await t.pumpAndSettle();
      await shoot(t, 'detail_loeschen_$mode');
    }, skip: outDir == null);
  }

  for (final dark in [false, true]) {
    final mode = dark ? 'dunkel' : 'hell';
    testWidgets('Screenshots Gerät & Energie ($mode)', (t) async {
      t.view.physicalSize = const Size(390, 1640) * 2;
      t.view.devicePixelRatio = 2;
      addTearDown(t.view.reset);
      final c = FakeCentral()..bonded.add('AA:BB');
      c.devices['AA:BB']!
        ..config[2] = 1
        ..batteryPct = 76;
      await t.runAsync(() => DeviceRegistry().save('AA:BB', 'Dictula-4892'));
      final conn = DeviceConnection(c, DeviceRegistry(), timeout: const Duration(milliseconds: 300));
      await t.runAsync(conn.start);
      await t.pumpWidget(
        RepaintBoundary(
          key: const Key('shot'),
          child: MaterialApp(
            debugShowCheckedModeBanner: false,
            theme: dark ? DictulaTheme.dark() : DictulaTheme.light(),
            home: DeviceSettingsScreen(settings: DeviceSettings(conn), onUnpaired: () {}),
          ),
        ),
      );
      for (var i = 0; i < 12; i++) {
        await t.runAsync(() => Future<void>.delayed(const Duration(milliseconds: 20)));
        await t.pump(const Duration(milliseconds: 100));
      }
      await shoot(t, 'geraet_energie_$mode');
      conn.dispose();
    }, skip: outDir == null);
  }
}
