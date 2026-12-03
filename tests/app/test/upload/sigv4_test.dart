// AWS Signature V4 gegen die Beispiele aus der AWS-Doku (tests/vectors/s3/sigv4_aws_examples.json).
import 'dart:convert';
import 'dart:io';

import 'package:dictula/upload/sigv4.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  final v = jsonDecode(File('../vectors/s3/sigv4_aws_examples.json').readAsStringSync()) as Map<String, dynamic>;
  final t = DateTime.utc(2013, 5, 24);

  for (final c in (v['cases'] as List).cast<Map<String, dynamic>>()) {
    test('Signatur ${c['name']}', () {
      final h = signV4(
        method: c['method'] as String,
        host: c['host'] as String,
        path: c['path'] as String,
        query: (c['query'] as Map).cast<String, String>(),
        headers: (c['headers'] as Map).cast<String, String>(),
        payloadSha256: c['payload_sha256'] as String,
        accessKey: v['access_key'] as String,
        secretKey: v['secret_key'] as String,
        region: v['region'] as String,
        now: t,
      );
      expect(h['x-amz-date'], v['amz_date']);
      expect(h['authorization'], contains('Signature=${c['signature']}'));
      expect(
        h['authorization'],
        startsWith('AWS4-HMAC-SHA256 Credential=AKIAIOSFODNN7EXAMPLE/20130524/us-east-1/s3/aws4_request'),
      );
    });
  }

  test('Pfad-Kodierung nach RFC 3986 (Leerzeichen, Umlaut, Schrägstrich bleibt)', () {
    expect(uriEncodePath('/inbox/2026/12/a b ä.md'), '/inbox/2026/12/a%20b%20%C3%A4.md');
  });
}
