// Task_28: Entrauschen vor der Spracherkennung – Schalter, Ausfallsicherheit, Länge/Abtastrate.
import 'dart:typed_data';

import 'package:dictula/transcribe/denoise.dart';
import 'package:flutter_test/flutter_test.dart';

class FakeDenoiser implements Denoiser {
  FakeDenoiser({this.fail = false, this.changeLength = false});
  final bool fail;
  final bool changeLength;
  int calls = 0;
  @override
  Future<Float32List> denoise(Float32List samples, int sampleRate) async {
    calls++;
    if (fail) throw StateError('Modell kaputt');
    final out = Float32List(changeLength ? samples.length - 7 : samples.length);
    for (var i = 0; i < out.length; i++) {
      out[i] = samples[i] * 0.5;
    }
    return out;
  }
}

void main() {
  final input = Float32List.fromList(List.generate(16000, (i) => (i % 100) / 100));

  test('Einstellung aus: Denoiser wird nicht gerufen, Samples unverändert', () async {
    final d = FakeDenoiser();
    final r = await prepareSamples(input, 16000, denoiser: d, enabled: false);
    expect(d.calls, 0);
    expect(r.samples, same(input));
    expect(r.denoised, isFalse);
  });

  test('Einstellung an: bereinigte Samples, gleiche Länge', () async {
    final d = FakeDenoiser();
    final r = await prepareSamples(input, 16000, denoiser: d, enabled: true);
    expect(d.calls, 1);
    expect(r.denoised, isTrue);
    expect(r.samples.length, input.length);
    expect(r.samples[50], closeTo(input[50] * 0.5, 1e-6));
  });

  test('ohne Modell (kein Denoiser): Original', () async {
    final r = await prepareSamples(input, 16000, denoiser: null, enabled: true);
    expect(r.samples, same(input));
    expect(r.denoised, isFalse);
  });

  test('Denoiser fällt aus: Transkription bekommt das Original', () async {
    final r = await prepareSamples(input, 16000, denoiser: FakeDenoiser(fail: true), enabled: true);
    expect(r.samples, same(input));
    expect(r.denoised, isFalse);
    expect(r.error, isA<StateError>());
  });

  test('Länge weicht ab: auf die Originallänge gebracht (Zeitbezug der Segmente bleibt)', () async {
    final r = await prepareSamples(input, 16000, denoiser: FakeDenoiser(changeLength: true), enabled: true);
    expect(r.samples.length, input.length);
    expect(r.samples.last, 0);
  });

  test('falsche Abtastrate: Original (Modelle erwarten 16 kHz)', () async {
    final d = FakeDenoiser();
    final r = await prepareSamples(input, 48000, denoiser: d, enabled: true);
    expect(d.calls, 0);
    expect(r.samples, same(input));
  });
}
