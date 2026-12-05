/// Upload nach Cloudflare R2 (docs/adr/0001-r2-upload.md): je Aufnahme `<schlüssel>.md` (Transkript)
/// und `<schlüssel>.opus|.wav` (Audio) unter `inbox/JJJJ/MM/`. Der Schlüssel wird beim ersten Upload
/// festgelegt und in `<name>.upload.json` gemerkt → Wiederholungen überschreiben dasselbe Objekt,
/// keine Doppel-Uploads. Nur Aufnahmen mit Transkript werden hochgeladen.
library;

import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

import '../storage/recording_store.dart';
import 'sigv4.dart';

abstract interface class ObjectStore {
  Future<void> put(String key, Uint8List body, String contentType);
}

String _two(int n) => n.toString().padLeft(2, '0');

/// `inbox/2026/12/2026-12-03_081400Z_r000007` (UTC; `_zeit-geschaetzt`, wenn die Zeit geschätzt ist).
String objectBaseKey(Recording r, DateTime startUtc, {required bool estimated}) {
  final t = startUtc.toUtc();
  final stamp = '${t.year}-${_two(t.month)}-${_two(t.day)}_${_two(t.hour)}${_two(t.minute)}${_two(t.second)}Z';
  return 'inbox/${t.year}/${_two(t.month)}/${stamp}_r${r.recId.toString().padLeft(6, '0')}'
      '${estimated ? '_zeit-geschaetzt' : ''}';
}

class UploadQueue {
  UploadQueue(this.store, this.bucket, {DateTime Function()? now, this.extraFields, this.holdBack})
    : _now = now ?? DateTime.now;

  final RecordingStore store;
  final ObjectStore bucket;

  /// Zusätzliche Frontmatter-Felder je Aufnahme (Titel, Ordner, KI-Anweisung; Task_21).
  final Map<String, String> Function(Recording)? extraFields;

  /// Noch nicht hochladen (KI-Assistent hat Titel/Ordner noch nicht vorgeschlagen; Task_23).
  final bool Function(Recording)? holdBack;
  final DateTime Function() _now;
  int? current;

  File _md(Recording r) => File('${store.dir.path}/${r.baseName}.md');
  File _mark(Recording r) => File('${store.dir.path}/${r.baseName}.upload.json');

  Future<bool> isUploaded(Recording r) async => _mark(r).existsSync() && (await _read(r))['done'] == true;

  Future<Map<String, dynamic>> _read(Recording r) async {
    try {
      return jsonDecode(await _mark(r).readAsString()) as Map<String, dynamic>;
    } catch (_) {
      return {};
    }
  }

  Future<void> _write(Recording r, Map<String, dynamic> m) async {
    final tmp = File('${_mark(r).path}.tmp');
    await tmp.writeAsString(jsonEncode(m), flush: true);
    await tmp.rename(_mark(r).path);
  }

  Future<List<Recording>> pending() async => [
    for (final r in await store.list())
      if (_md(r).existsSync() && !(holdBack?.call(r) ?? false) && !await isUploaded(r)) r,
  ];

  Future<String> _keyFor(Recording r) async {
    final m = await _read(r);
    if (m['key'] is String) return m['key'] as String;
    final times = estimateStartTimes(await store.list(), nowS: _now().millisecondsSinceEpoch ~/ 1000);
    final t = times[r.recId]!;
    final key = objectBaseKey(r, DateTime.fromMillisecondsSinceEpoch(t.s * 1000, isUtc: true), estimated: t.estimated);
    await _write(r, {'key': key, 'done': false});
    return key;
  }

  Future<void> _upload(Recording r) async {
    final key = await _keyFor(r);
    final audio = store.mediaFile(r);
    final ext = r.file.split('.').last;
    await bucket.put('$key.$ext', await audio.readAsBytes(), ext == 'wav' ? 'audio/wav' : 'audio/ogg');
    final md = withFrontmatterFields(await _md(r).readAsString(), extraFields?.call(r) ?? const {});
    await bucket.put('$key.md', Uint8List.fromList(utf8.encode(md)), 'text/markdown; charset=utf-8');
    await _write(r, {...await _read(r), 'key': key, 'done': true, 'at': _now().toUtc().toIso8601String()});
  }

  /// Lädt alle offenen Aufnahmen hoch; Fehler einer Aufnahme halten die anderen nicht auf.
  Future<int> runOnce({void Function()? onChange}) async {
    var ok = 0;
    for (final r in await pending()) {
      current = r.recId;
      onChange?.call();
      try {
        await _upload(r);
        ok++;
      } catch (_) {
        // bleibt offen, nächster Lauf versucht es erneut
      }
      current = null;
      onChange?.call();
    }
    return ok;
  }

  /// „Erneut hochladen“ aus dem Detail: gleiche Schlüssel, Objekte werden überschrieben.
  Future<void> reupload(Recording r) => _upload(r);

  /// Erneut an die Claude-Routine senden (z. B. nach dem Verschieben in einen Ordner mit
  /// KI-Anweisung): neues Objekt `<schlüssel>_<n>`, damit die Routine es als offen sieht.
  Future<void> resend(Recording r) async {
    final base = await _keyFor(r);
    final m = await _read(r);
    final n = ((m['sent'] as int?) ?? 1) + 1;
    final key = '${base}_$n';
    final ext = r.file.split('.').last;
    await bucket.put('$key.$ext', await store.mediaFile(r).readAsBytes(), ext == 'wav' ? 'audio/wav' : 'audio/ogg');
    final md = withFrontmatterFields(await _md(r).readAsString(), extraFields?.call(r) ?? const {});
    await bucket.put('$key.md', Uint8List.fromList(utf8.encode(md)), 'text/markdown; charset=utf-8');
    await _write(r, {...m, 'key': base, 'done': true, 'sent': n});
  }
}

/// Fügt [fields] als JSON-Strings vor dem Ende des Frontmatters ein (vorhandene Schlüssel ersetzt).
String withFrontmatterFields(String md, Map<String, String> fields) {
  if (fields.isEmpty || !md.startsWith('---\n')) return md;
  final lines = md.split('\n');
  final end = lines.indexOf('---', 1);
  if (end < 0) return md;
  final head = lines.sublist(1, end).where((l) => !fields.keys.any((k) => l.startsWith('$k: '))).toList();
  return [
    '---',
    ...head,
    for (final e in fields.entries) '${e.key}: ${jsonEncode(e.value)}',
    ...lines.sublist(end),
  ].join('\n');
}

/// Zugang zu R2 (S3-API). Endpoint `https://<konto-id>.r2.cloudflarestorage.com`, Region `auto`.
class R2Config {
  const R2Config({required this.endpoint, required this.bucket, required this.accessKey, required this.secretKey});
  final String endpoint;
  final String bucket;
  final String accessKey;
  final String secretKey;

  bool get complete => [endpoint, bucket, accessKey, secretKey].every((s) => s.trim().isNotEmpty);
}

class R2ObjectStore implements ObjectStore {
  R2ObjectStore(this.config, {HttpClient Function()? client}) : _client = client ?? HttpClient.new;
  final R2Config config;
  final HttpClient Function() _client;

  @override
  Future<void> put(String key, Uint8List body, String contentType) async {
    final base = Uri.parse(config.endpoint.trim());
    final path = '/${config.bucket.trim()}/$key';
    final headers = signV4(
      method: 'PUT',
      host: base.host,
      path: path,
      headers: {'content-type': contentType},
      payloadSha256: sha256Hex(body),
      accessKey: config.accessKey.trim(),
      secretKey: config.secretKey.trim(),
    );
    final c = _client();
    try {
      final req = await c.openUrl('PUT', base.replace(path: uriEncodePath(path)));
      headers.forEach((k, v) {
        if (k != 'host') req.headers.set(k, v);
      });
      req.contentLength = body.length;
      req.add(body);
      final rsp = await req.close();
      final text = await rsp.transform(utf8.decoder).join();
      if (rsp.statusCode != 200) throw HttpException('R2 PUT $key: HTTP ${rsp.statusCode} $text');
    } finally {
      c.close(force: true);
    }
  }
}
