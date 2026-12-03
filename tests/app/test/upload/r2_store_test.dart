// R2-Client gegen einen lokalen Testserver: Pfad, signierte Header, Prüfsumme des Inhalts, Fehler.
import 'dart:io';
import 'dart:typed_data';

import 'package:crypto/crypto.dart';
import 'package:dictula/upload/upload_queue.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  late HttpServer server;
  final seen = <HttpRequest>[];
  final bodies = <List<int>>[];
  var status = 200;

  setUp(() async {
    seen.clear();
    bodies.clear();
    status = 200;
    server = await HttpServer.bind(InternetAddress.loopbackIPv4, 0);
    server.listen((req) async {
      seen.add(req);
      bodies.add(await req.fold<List<int>>([], (a, b) => a..addAll(b)));
      req.response.statusCode = status;
      await req.response.close();
    });
  });
  tearDown(() => server.close(force: true));

  R2ObjectStore store() => R2ObjectStore(
    R2Config(endpoint: 'http://127.0.0.1:${server.port}', bucket: 'dictula-inbox', accessKey: 'AK', secretKey: 'SK'),
  );

  test('PUT mit Bucket im Pfad, SigV4-Headern und Inhalts-Hash', () async {
    final body = Uint8List.fromList('Hallo'.codeUnits);
    await store().put('inbox/2026/12/a b.md', body, 'text/markdown; charset=utf-8');
    final r = seen.single;
    expect(r.method, 'PUT');
    expect(r.uri.path, '/dictula-inbox/inbox/2026/12/a%20b.md');
    expect(r.headers.value('authorization'), startsWith('AWS4-HMAC-SHA256 Credential=AK/'));
    expect(r.headers.value('authorization'), contains('/auto/s3/aws4_request'));
    expect(r.headers.value('x-amz-content-sha256'), sha256.convert(body).toString());
    expect(bodies.single, body);
  });

  test('HTTP-Fehler wird gemeldet', () async {
    status = 403;
    await expectLater(store().put('k', Uint8List(1), 'text/plain'), throwsA(isA<HttpException>()));
  });

  test('unvollständige Konfiguration erkennbar', () {
    expect(const R2Config(endpoint: 'x', bucket: '', accessKey: 'a', secretKey: 's').complete, isFalse);
  });
}
