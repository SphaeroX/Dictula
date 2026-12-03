// Rendert Screens als PNG (390×844, hell/dunkel) mit echter Roboto- und Icon-Schrift für den
// Abgleich mit den abgenommenen Entwürfen. Nur mit DICTULA_SCREENSHOTS=<Zielordner>:
//   DICTULA_SCREENSHOTS=build/screenshots flutter test test/ui/screenshots_test.dart
import 'dart:io';
import 'dart:ui' as ui;

import 'package:dictula/ble/device_connection.dart';
import 'package:dictula/ble/device_registry.dart';
import 'package:dictula/ui/home/home_screen.dart';
import 'package:dictula/ui/pairing/pairing_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter/rendering.dart';
import 'package:flutter/services.dart';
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
}
