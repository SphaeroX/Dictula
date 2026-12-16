// Fehler 2026-12-16: Hugging Face hat den Parakeet-Encoder auf `main` ersetzt (andere Größe/Hash);
// Downloads über `resolve/main` scheitern dann an der SHA-256-Prüfung. Katalog-URLs zeigen deshalb
// auf feste Commits, deren Dateien zu Größe und Hash im Katalog passen.
import 'package:dictula/transcribe/model_manager.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  test('Hugging-Face-URLs der Erkennungsmodelle sind auf einen Commit festgelegt', () {
    for (final s in asrCatalog) {
      for (final f in s.files) {
        if (!f.url.contains('huggingface.co')) continue;
        expect(f.url, isNot(contains('/resolve/main/')), reason: '${s.name}/${f.name}');
        expect(f.url, matches(RegExp(r'/resolve/[0-9a-f]{40}/')), reason: '${s.name}/${f.name}');
      }
    }
  });
}
