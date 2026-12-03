import 'package:dictula/player/player_controller.dart';
import 'package:flutter_test/flutter_test.dart';

import '../support/fake_audio.dart';

Future<void> tick() => Future<void>.delayed(Duration.zero);

void main() {
  test('laden → bereit mit Dauer, Play/Pause wechselt', () async {
    final b = FakeAudioBackend();
    final p = PlayerController(b);
    expect(p.state, PlayerState.idle);
    await p.open('/x.opus');
    expect(p.state, PlayerState.paused);
    expect(p.duration, const Duration(seconds: 134));
    await p.toggle();
    expect(p.state, PlayerState.playing);
    expect(b.playing, isTrue);
    await p.toggle();
    expect(p.state, PlayerState.paused);
    expect(b.playing, isFalse);
  });

  test('Position folgt dem Backend', () async {
    final b = FakeAudioBackend();
    final p = PlayerController(b);
    await p.open('/x.opus');
    await p.toggle();
    b.advance(const Duration(seconds: 47));
    await tick();
    expect(p.position, const Duration(seconds: 47));
  });

  test('Seek und ±10 s, begrenzt auf 0 … Dauer', () async {
    final b = FakeAudioBackend();
    final p = PlayerController(b);
    await p.open('/x.opus');
    await p.seek(const Duration(seconds: 60));
    expect(b.position, const Duration(seconds: 60));
    await p.skip(const Duration(seconds: 10));
    expect(p.position, const Duration(seconds: 70));
    await p.seek(const Duration(seconds: 5));
    await p.skip(const Duration(seconds: -10));
    expect(p.position, Duration.zero);
    await p.seek(const Duration(seconds: 200));
    expect(p.position, const Duration(seconds: 134));
  });

  test('Ende → pausiert, nächstes Play beginnt von vorn', () async {
    final b = FakeAudioBackend(length: const Duration(seconds: 3));
    final p = PlayerController(b);
    await p.open('/x.opus');
    await p.toggle();
    b.advance(const Duration(seconds: 5));
    await tick();
    expect(p.state, PlayerState.completed);
    await p.toggle();
    expect(b.position, Duration.zero);
    expect(p.state, PlayerState.playing);
  });

  test('Datei nicht lesbar → Fehlerzustand', () async {
    final b = FakeAudioBackend()..failLoad = true;
    final p = PlayerController(b);
    await p.open('/kaputt.opus');
    expect(p.state, PlayerState.error);
  });

  test('dispose gibt das Backend frei', () async {
    final b = FakeAudioBackend();
    final p = PlayerController(b);
    await p.open('/x.opus');
    p.dispose();
    await tick();
    expect(b.disposed, isTrue);
  });
}
