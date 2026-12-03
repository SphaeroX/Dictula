// Aufnahme-Detail (docs/design.md, Screens 4–5): Player, Metadaten, Teilen, Löschen.
import 'package:dictula/player/player_controller.dart';
import 'package:dictula/storage/recording.dart';
import 'package:dictula/ui/detail/detail_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';

import '../support/fake_audio.dart';

Recording rec({int? unixS = 1796285640, String time = 'synced'}) => Recording(
  recId: 7,
  file: 'dictula_r000007.opus',
  bootId: 3,
  rtcMs: 0,
  unixS: unixS,
  time: time,
  codec: 'opus',
  frames: 6700,
  durationS: 134,
  bytes: 319488,
  crc32: 1,
  syncedAtMs: 0,
);

void main() {
  Future<(FakeAudioBackend, List<String>)> pump(WidgetTester t, {Recording? r, bool dark = false}) async {
    final b = FakeAudioBackend();
    final calls = <String>[];
    await t.pumpWidget(
      MaterialApp(
        theme: dark ? DictulaTheme.dark() : DictulaTheme.light(),
        home: DetailScreen(
          recording: r ?? rec(),
          path: '/daten/dictula_r000007.opus',
          player: PlayerController(b),
          now: () => DateTime.fromMillisecondsSinceEpoch(1796285640 * 1000).add(const Duration(hours: 1)),
          onShare: () async => calls.add('share'),
          onDelete: () async => calls.add('delete'),
        ),
      ),
    );
    await t.pump();
    await t.pump();
    return (b, calls);
  }

  testWidgets('zeigt Titel, Player, Details und Transkript-Platzhalter', (t) async {
    final (b, _) = await pump(t);
    final start = DateTime.fromMillisecondsSinceEpoch(1796285640 * 1000);
    final hhmm = '${start.hour.toString().padLeft(2, '0')}:${start.minute.toString().padLeft(2, '0')}';
    expect(find.text('Heute, $hhmm'), findsOneWidget);
    expect(b.loaded, '/daten/dictula_r000007.opus');
    expect(find.text('0:00'), findsNWidgets(2)); // große Anzeige + Startzeit
    expect(find.text('2:14'), findsNWidgets(2)); // Endzeit + Dauer in den Details
    expect(find.text('TRANSKRIPT'), findsOneWidget);
    expect(find.text('Noch nicht transkribiert'), findsOneWidget);
    expect(find.text('DETAILS'), findsOneWidget);
    expect(find.text('312 KB · Opus'), findsOneWidget);
    expect(find.text('Synchronisiert'), findsOneWidget);
  });

  testWidgets('Play/Pause und ±10 s', (t) async {
    final (b, _) = await pump(t);
    await t.tap(find.byTooltip('Abspielen'));
    await t.pump();
    expect(b.playing, isTrue);
    expect(find.byTooltip('Pause'), findsOneWidget);
    await t.tap(find.byTooltip('10 s vor'));
    await t.pump();
    expect(b.position, const Duration(seconds: 10));
    expect(find.text('0:10'), findsNWidgets(2));
    await t.tap(find.byTooltip('Pause'));
    await t.pump();
    expect(b.playing, isFalse);
  });

  testWidgets('Löschen fragt nach, Abbrechen tut nichts, Löschen ruft onDelete', (t) async {
    final (_, calls) = await pump(t);
    await t.tap(find.widgetWithText(TextButton, 'Löschen'));
    await t.pumpAndSettle();
    expect(find.text('Aufnahme löschen?'), findsOneWidget);
    await t.tap(find.text('Abbrechen'));
    await t.pumpAndSettle();
    expect(calls, isEmpty);
    await t.tap(find.widgetWithText(TextButton, 'Löschen'));
    await t.pumpAndSettle();
    await t.tap(find.descendant(of: find.byType(AlertDialog), matching: find.text('Löschen')));
    await t.pumpAndSettle();
    expect(calls, ['delete']);
  });

  testWidgets('Teilen', (t) async {
    final (_, calls) = await pump(t);
    await t.tap(find.byTooltip('Teilen'));
    await t.pump();
    expect(calls, ['share']);
  });

  testWidgets('geschätzte Zeit wird gekennzeichnet', (t) async {
    await pump(t, r: rec(unixS: null, time: 'unknown'));
    expect(find.textContaining('geschätzt'), findsWidgets);
  });
}
