// Wählbare Spracherkennung (Task_22): Katalog, Engine-Konfiguration je Modelltyp, aktives Modell,
// Laden/Löschen je Modell. Orakel: Dateien, Größen und SHA-256 laut Hugging-Face-API (2026-12-05),
// Sprachparameter laut sherpa-onnx-Doku (Canary: src_lang = tgt_lang = de → Transkription statt Übersetzung).
import 'dart:io';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:dictula/transcribe/asr_models.dart';
import 'package:dictula/transcribe/model_manager.dart';
import 'package:dictula/transcribe/sherpa_engine.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:shared_preferences/shared_preferences.dart';

void main() {
  setUp(() => SharedPreferences.setMockInitialValues({}));

  test('Katalog: Parakeet v3 (Standard) und Canary 180M Flash mit geprüften Dateien', () {
    expect(asrCatalog.first, same(parakeetV3));
    expect(parakeetV3.kind, AsrKind.nemoTransducer);
    expect(canary180m.kind, AsrKind.canary);
    expect(canary180m.files.map((f) => f.name), ['encoder.int8.onnx', 'decoder.int8.onnx', 'tokens.txt']);
    expect(canary180m.totalBytes, 132678643 + 74437848 + 53555);
    expect(canary180m.files.first.sha256, '7a75b4e2a5857a6dcc0819503bbe3fad66943db4a3ccf21d3f27c633667d303f');
    expect(canary180m.files[2].sha256, '2dae6fc7815f9640645e0c765522b278ee0cef49b482d91f6913e334628d3e77');
    for (final s in asrCatalog) {
      expect(s.files.every((f) => f.url.startsWith('https://huggingface.co/')), isTrue);
      expect(s.label, isNotEmpty);
    }
    expect(asrCatalog.map((s) => s.name).toSet(), hasLength(asrCatalog.length));
  });

  test('Engine-Konfiguration: Transducer bzw. Canary Deutsch→Deutsch', () {
    final p = modelConfigFor(parakeetV3, '/m', numThreads: 2);
    expect(p.modelType, 'nemo_transducer');
    expect(p.transducer.encoder, '/m/encoder.int8.onnx');
    expect(p.transducer.joiner, '/m/joiner.int8.onnx');
    expect(p.tokens, '/m/tokens.txt');
    expect(p.numThreads, 2);
    final c = modelConfigFor(canary180m, '/c');
    expect(c.canary.encoder, '/c/encoder.int8.onnx');
    expect(c.canary.decoder, '/c/decoder.int8.onnx');
    expect(c.canary.srcLang, 'de');
    expect(c.canary.tgtLang, 'de');
    expect(c.canary.usePnc, isTrue);
    expect(c.tokens, '/c/tokens.txt');
    expect(c.transducer.encoder, isEmpty);
  });

  group('AsrModels', () {
    late Directory dir;
    setUp(() => dir = Directory.systemTemp.createTempSync('dictula_asr_'));
    tearDown(() => dir.deleteSync(recursive: true));

    final data = Uint8List.fromList(List.generate(1000, (i) => i & 0xFF));
    AsrModelSpec fake(String name) => AsrModelSpec(
      name: name,
      label: name,
      files: [ModelFile('x.bin', 'unused', data.length, sha256.convert(data).toString())],
    );

    Future<AsrModels> open(
      List<AsrModelSpec> catalog, {
      Future<void> Function(AsrModelSpec, void Function(double))? download,
    }) async {
      final m = AsrModels(
        ModelManager(dir),
        catalog: catalog,
        download:
            download ??
            (s, p) async {
              final d = Directory('${dir.path}/${s.name}')..createSync(recursive: true);
              p(0.5);
              File('${d.path}/x.bin').writeAsBytesSync(data);
              p(1);
            },
      );
      await m.init();
      return m;
    }

    test('Standard ist das erste Modell; Auswahl übersteht Neustart', () async {
      final a = fake('a'), b = fake('b');
      final m = await open([a, b]);
      expect(m.active, same(a));
      await m.select(b);
      final m2 = await open([a, b]);
      expect(m2.active, same(b));
    });

    test('eigener Schlüssel: zwei Kataloge stören sich nicht (Spracherkennung, KI-Assistent)', () async {
      final a = fake('a'), b = fake('b');
      final asr = AsrModels(ModelManager(dir), catalog: [a, b]);
      final llm = AsrModels(ModelManager(dir), catalog: [a, b], prefsKey: 'llm_model');
      await asr.init();
      await llm.init();
      await llm.select(b);
      final asr2 = AsrModels(ModelManager(dir), catalog: [a, b]);
      await asr2.init();
      expect(asr2.active, same(a));
      final llm2 = AsrModels(ModelManager(dir), catalog: [a, b], prefsKey: 'llm_model');
      await llm2.init();
      expect(llm2.active, same(b));
    });

    test('unbekanntes gespeichertes Modell → Standard', () async {
      SharedPreferences.setMockInitialValues({'asr_model': 'gibt-es-nicht'});
      final a = fake('a');
      final m = await open([a]);
      expect(m.active, same(a));
    });

    test('laden: Fortschritt je Modell, danach bereit; löschen entfernt die Dateien', () async {
      final a = fake('a'), b = fake('b');
      final m = await open([a, b]);
      expect(m.isReady(b), isFalse);
      final seen = <double?>[];
      m.addListener(() => seen.add(m.progressOf(b)));
      await m.load(b);
      expect(seen, containsAllInOrder([0.5, 1.0]));
      expect(m.isReady(b), isTrue);
      expect(m.progressOf(b), isNull);
      await m.delete(b);
      expect(m.isReady(b), isFalse);
      expect(Directory('${dir.path}/b').existsSync(), isFalse);
    });

    test('Fehler beim Laden wird je Modell gemerkt und beim nächsten Versuch gelöscht', () async {
      final a = fake('a');
      var fail = true;
      final m = await open(
        [a],
        download: (s, p) async {
          if (fail) throw const SocketException('weg');
          Directory('${dir.path}/${s.name}').createSync(recursive: true);
          File('${dir.path}/${s.name}/x.bin').writeAsBytesSync(data);
        },
      );
      await m.load(a);
      expect(m.errorOf(a), isA<SocketException>());
      fail = false;
      await m.load(a);
      expect(m.errorOf(a), isNull);
      expect(m.isReady(a), isTrue);
    });

    test('aktives Modell wird nicht gelöscht', () async {
      final a = fake('a');
      final m = await open([a]);
      await m.load(a);
      expect(() => m.delete(a), throwsStateError);
      expect(m.isReady(a), isTrue);
    });
  });

  test('Download wiederholt Abbrüche automatisch (Fortsetzen per Range)', () async {
    final dir = Directory.systemTemp.createTempSync('dictula_retry_');
    final body = Uint8List.fromList(List.generate(50000, (i) => (i * 5) & 0xFF));
    var calls = 0;
    final server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
    server.listen((req) async {
      calls++;
      final range = req.headers.value('range');
      final start = range == null ? 0 : int.parse(RegExp(r'bytes=(\d+)-').firstMatch(range)!.group(1)!);
      if (range != null) req.response.statusCode = 206;
      final rest = body.sublist(start);
      req.response.contentLength = rest.length;
      if (calls < 3) {
        final sock = await req.response.detachSocket(writeHeaders: true);
        sock.add(rest.sublist(0, 10000));
        await sock.flush();
        sock.destroy();
        return;
      }
      req.response.add(rest);
      await req.response.close();
    });
    final spec = AsrModelSpec(
      name: 'r',
      files: [
        ModelFile('x.bin', 'http://127.0.0.1:${server.port}/x.bin', body.length, sha256.convert(body).toString()),
      ],
    );
    try {
      await ModelManager(dir).ensure(spec, retries: 3, retryDelay: Duration.zero);
      expect(File('${dir.path}/r/x.bin').readAsBytesSync(), body);
      expect(calls, 3);
    } finally {
      await server.close(force: true);
      dir.deleteSync(recursive: true);
    }
  });

  test('Text glätten: keine Leerzeichen vor Satzzeichen (Canary), doppelte Leerzeichen weg', () {
    expect(
      tidyAsrText('Samstag Milch , Haferflocken und zwei Paprika . Außerdem  heute ?'),
      'Samstag Milch, Haferflocken und zwei Paprika. Außerdem heute?',
    );
    expect(tidyAsrText('Preis: 3,50 Euro.'), 'Preis: 3,50 Euro.');
  });
}
