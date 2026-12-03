// Modell-Download: Prüfsumme, Fortsetzen per Range, kaputte Datei neu laden (lokaler Testserver).
import 'dart:io';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:dictula/transcribe/model_manager.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  late HttpServer server;
  late Directory dir;
  final a = Uint8List.fromList(List.generate(100000, (i) => (i * 7) & 0xFF));
  final b = Uint8List.fromList(List.generate(5000, (i) => (i * 3) & 0xFF));
  final ranges = <String?>[];
  var failAfter = -1; // Bytes, nach denen die Verbindung abbricht

  setUp(() async {
    dir = Directory.systemTemp.createTempSync('dictula_model_');
    ranges.clear();
    failAfter = -1;
    server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
    server.listen((req) async {
      final data = req.uri.path.endsWith('a.onnx') ? a : b;
      final range = req.headers.value('range');
      ranges.add(range);
      var start = 0;
      if (range != null) {
        start = int.parse(RegExp(r'bytes=(\d+)-').firstMatch(range)!.group(1)!);
        req.response.statusCode = 206;
      }
      final body = data.sublist(start);
      req.response.contentLength = body.length;
      if (failAfter >= 0 && failAfter < body.length) {
        final sock = await req.response.detachSocket(writeHeaders: true);
        sock.add(body.sublist(0, failAfter));
        await sock.flush();
        sock.destroy();
        return;
      }
      req.response.add(body);
      await req.response.close();
    });
  });
  tearDown(() async {
    await server.close(force: true);
    dir.deleteSync(recursive: true);
  });

  AsrModelSpec spec() => AsrModelSpec(
    name: 'test',
    files: [
      ModelFile('a.onnx', 'http://127.0.0.1:${server.port}/a.onnx', a.length, sha256.convert(a).toString()),
      ModelFile('b.txt', 'http://127.0.0.1:${server.port}/b.txt', b.length, sha256.convert(b).toString()),
    ],
  );

  test('lädt alle Dateien, prüft Prüfsummen, meldet Fortschritt', () async {
    final m = ModelManager(dir);
    final progress = <double>[];
    await m.ensure(spec(), onProgress: progress.add);
    expect(File('${dir.path}/test/a.onnx').readAsBytesSync(), a);
    expect(await m.isReady(spec()), isTrue);
    expect(progress.last, 1.0);
  });

  test('Abbruch → nächster Aufruf setzt per Range fort', () async {
    final m = ModelManager(dir);
    failAfter = 40000;
    await expectLater(m.ensure(spec()), throwsA(isA<Exception>()));
    expect(await m.isReady(spec()), isFalse);
    failAfter = -1;
    await m.ensure(spec());
    expect(ranges, contains('bytes=40000-'));
    expect(File('${dir.path}/test/a.onnx').readAsBytesSync(), a);
  });

  test('falsche Prüfsumme → Datei verworfen, Fehler', () async {
    final m = ModelManager(dir);
    final bad = AsrModelSpec(name: 'test', files: [ModelFile('b.txt', spec().files[1].url, b.length, '00' * 32)]);
    await expectLater(m.ensure(bad), throwsA(isA<ModelChecksumException>()));
    expect(File('${dir.path}/test/b.txt').existsSync(), isFalse);
  });

  test('vorhandene, korrekte Dateien werden nicht neu geladen', () async {
    final m = ModelManager(dir);
    await m.ensure(spec());
    ranges.clear();
    await m.ensure(spec());
    expect(ranges, isEmpty);
  });
}
