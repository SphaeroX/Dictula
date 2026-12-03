// Transkript im Detail, Status in der Liste (docs/design.md, Screens 1, 4, 5).
import 'package:dictula/player/player_controller.dart';
import 'package:dictula/storage/recording.dart';
import 'package:dictula/ui/detail/detail_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';

import '../support/fake_audio.dart';

Recording rec() => Recording(
  recId: 7,
  file: 'dictula_r000007.opus',
  bootId: 3,
  rtcMs: 0,
  unixS: 1796285640,
  time: 'synced',
  codec: 'opus',
  frames: 6700,
  durationS: 134,
  bytes: 319488,
  crc32: 1,
  syncedAtMs: 0,
);

void main() {
  Future<void> pump(WidgetTester t, {String? transcript, bool transcribing = false, String? model}) async {
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: DetailScreen(
          recording: rec(),
          path: '/x.opus',
          player: PlayerController(FakeAudioBackend()),
          transcript: transcript,
          transcriptModel: model,
          transcribing: transcribing,
          onShare: () async {},
          onDelete: () async {},
        ),
      ),
    );
    await t.pump();
  }

  testWidgets('Transkript und Modell werden angezeigt, Chip „Transkribiert“', (t) async {
    await pump(t, transcript: 'Einkaufsliste für Samstag.', model: 'parakeet-tdt-0.6b-v3-int8');
    expect(find.text('Einkaufsliste für Samstag.'), findsOneWidget);
    expect(find.text('Noch nicht transkribiert'), findsNothing);
    expect(find.text('Transkribiert'), findsOneWidget);
    expect(find.text('Parakeet, Deutsch'), findsOneWidget);
  });

  testWidgets('während der Erkennung: Busy-Chip', (t) async {
    await pump(t, transcribing: true);
    expect(find.text('Wird transkribiert …'), findsOneWidget);
  });
}
