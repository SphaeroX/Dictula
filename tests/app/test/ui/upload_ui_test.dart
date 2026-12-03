// Cloud-Ablage einrichten, Upload-Status im Detail (Task_18).
import 'package:dictula/player/player_controller.dart';
import 'package:dictula/storage/recording.dart';
import 'package:dictula/ui/cloud/cloud_settings_screen.dart';
import 'package:dictula/ui/detail/detail_screen.dart';
import 'package:dictula/ui/theme/theme.dart';
import 'package:dictula/upload/upload_queue.dart';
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
  testWidgets('Cloud-Ablage: Felder ausfüllen, Schlüssel verdeckt, Speichern liefert die Werte', (t) async {
    R2Config? saved;
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: CloudSettingsScreen(initial: null, onSave: (c) async => saved = c),
      ),
    );
    expect(find.text('Cloud-Ablage'), findsOneWidget);
    final save = find.widgetWithText(FilledButton, 'Speichern');
    expect(t.widget<FilledButton>(save).onPressed, isNull); // unvollständig
    await t.enterText(find.widgetWithText(TextField, 'Endpoint'), 'https://abc.r2.cloudflarestorage.com');
    await t.enterText(find.widgetWithText(TextField, 'Bucket'), 'dictula-inbox');
    await t.enterText(find.widgetWithText(TextField, 'Zugangsschlüssel-ID'), 'AKID');
    await t.enterText(find.widgetWithText(TextField, 'Geheimer Schlüssel'), 'SECRET');
    await t.pump();
    final secret = t.widget<TextField>(find.widgetWithText(TextField, 'Geheimer Schlüssel'));
    expect(secret.obscureText, isTrue);
    await t.tap(save);
    await t.pump();
    expect(saved!.bucket, 'dictula-inbox');
    expect(saved!.secretKey, 'SECRET');
  });

  testWidgets('Detail: hochgeladen → Chip „Hochgeladen“ und „Erneut hochladen“', (t) async {
    var re = 0;
    await t.pumpWidget(
      MaterialApp(
        theme: DictulaTheme.light(),
        home: DetailScreen(
          recording: rec(),
          path: '/x.opus',
          player: PlayerController(FakeAudioBackend()),
          transcript: 'Text',
          uploaded: true,
          onReupload: () async => re++,
          onShare: () async {},
          onDelete: () async {},
        ),
      ),
    );
    await t.pump();
    expect(find.text('Hochgeladen'), findsOneWidget);
    await t.tap(find.text('Erneut hochladen'));
    await t.pump();
    expect(re, 1);
  });
}
