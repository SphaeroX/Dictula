/// AWS Signature Version 4 für die S3-API von Cloudflare R2 (Region `auto`).
/// Ohne AWS-SDK: nur HMAC-SHA256 aus `crypto`. Geprüft gegen die Beispiele der AWS-Doku
/// (tests/vectors/s3/sigv4_aws_examples.json).
library;

import 'dart:convert';

import 'package:crypto/crypto.dart';

const _unreserved = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.~';

String _uriEncode(String s, {required bool keepSlash}) {
  final out = StringBuffer();
  for (final b in utf8.encode(s)) {
    final c = String.fromCharCode(b);
    if (_unreserved.contains(c) || (keepSlash && c == '/')) {
      out.write(c);
    } else {
      out.write('%${b.toRadixString(16).toUpperCase().padLeft(2, '0')}');
    }
  }
  return out.toString();
}

/// Objektpfad kodieren (RFC 3986, `/` bleibt).
String uriEncodePath(String path) => _uriEncode(path, keepSlash: true);

String sha256Hex(List<int> data) => sha256.convert(data).toString();

List<int> _hmac(List<int> key, String msg) => Hmac(sha256, key).convert(utf8.encode(msg)).bytes;

String _two(int n) => n.toString().padLeft(2, '0');

/// Liefert die zu setzenden Header (`authorization`, `x-amz-date`, `x-amz-content-sha256`, `host`
/// und die übergebenen). Header-Namen klein schreiben.
Map<String, String> signV4({
  required String method,
  required String host,
  required String path,
  Map<String, String> query = const {},
  Map<String, String> headers = const {},
  required String payloadSha256,
  required String accessKey,
  required String secretKey,
  String region = 'auto',
  String service = 's3',
  DateTime? now,
}) {
  final t = (now ?? DateTime.now()).toUtc();
  final date = '${t.year}${_two(t.month)}${_two(t.day)}';
  final amzDate = '${date}T${_two(t.hour)}${_two(t.minute)}${_two(t.second)}Z';
  final all = <String, String>{
    for (final e in headers.entries) e.key.toLowerCase(): e.value.trim(),
    'host': host,
    'x-amz-content-sha256': payloadSha256,
    'x-amz-date': amzDate,
  };
  final names = all.keys.toList()..sort();
  final canonicalHeaders = names.map((n) => '$n:${all[n]}\n').join();
  final signedHeaders = names.join(';');
  final qk = query.keys.toList()..sort();
  final canonicalQuery = qk
      .map((k) => '${_uriEncode(k, keepSlash: false)}=${_uriEncode(query[k]!, keepSlash: false)}')
      .join('&');
  final canonicalRequest = [
    method,
    uriEncodePath(path),
    canonicalQuery,
    canonicalHeaders,
    signedHeaders,
    payloadSha256,
  ].join('\n');
  final scope = '$date/$region/$service/aws4_request';
  final stringToSign = ['AWS4-HMAC-SHA256', amzDate, scope, sha256Hex(utf8.encode(canonicalRequest))].join('\n');
  var k = _hmac(utf8.encode('AWS4$secretKey'), date);
  k = _hmac(k, region);
  k = _hmac(k, service);
  k = _hmac(k, 'aws4_request');
  final signature = Hmac(sha256, k).convert(utf8.encode(stringToSign)).toString();
  return {
    ...all,
    'authorization':
        'AWS4-HMAC-SHA256 Credential=$accessKey/$scope, SignedHeaders=$signedHeaders, Signature=$signature',
  };
}
