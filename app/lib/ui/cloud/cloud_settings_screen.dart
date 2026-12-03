/// Cloud-Ablage (R2) einrichten: Felder wie im abgenommenen Einrichtungs-Screen (Screen 8),
/// Schlüssel verdeckt; gespeichert wird nur im sicheren Speicher (cloud_config.dart).
library;

import 'package:flutter/material.dart';

import '../../upload/upload_queue.dart';
import '../theme/theme.dart';
import '../widgets/section_label.dart';

class CloudSettingsScreen extends StatefulWidget {
  const CloudSettingsScreen({super.key, required this.initial, required this.onSave});
  final R2Config? initial;
  final Future<void> Function(R2Config) onSave;

  @override
  State<CloudSettingsScreen> createState() => _CloudSettingsScreenState();
}

class _CloudSettingsScreenState extends State<CloudSettingsScreen> {
  late final _endpoint = TextEditingController(text: widget.initial?.endpoint);
  late final _bucket = TextEditingController(text: widget.initial?.bucket);
  late final _access = TextEditingController(text: widget.initial?.accessKey);
  late final _secret = TextEditingController(text: widget.initial?.secretKey);
  bool _saving = false;

  R2Config get _config =>
      R2Config(endpoint: _endpoint.text, bucket: _bucket.text, accessKey: _access.text, secretKey: _secret.text);

  @override
  void dispose() {
    for (final c in [_endpoint, _bucket, _access, _secret]) {
      c.dispose();
    }
    super.dispose();
  }

  Widget _field(String label, TextEditingController c, {String? hint, bool secret = false, String? help}) => Padding(
    padding: const EdgeInsets.only(bottom: DictulaSpace.s4),
    child: TextField(
      controller: c,
      obscureText: secret,
      autocorrect: false,
      enableSuggestions: !secret,
      onChanged: (_) => setState(() {}),
      decoration: InputDecoration(labelText: label, hintText: hint, helperText: help, helperMaxLines: 3),
    ),
  );

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final s = Theme.of(context).colorScheme;
    final complete = _config.complete && !_saving;
    return Scaffold(
      appBar: AppBar(title: const Text('Cloud-Ablage')),
      body: ListView(
        padding: const EdgeInsets.all(DictulaSpace.s4),
        children: [
          Text(
            'Transkripte und Audio werden nach jeder Erkennung in deinen Cloudflare-R2-Bucket geladen. '
            'Lege dafür ein API-Token nur für diesen Bucket an (Objekt lesen und schreiben).',
            style: t.bodyMedium?.copyWith(color: s.onSurfaceVariant),
          ),
          const SectionLabel('ZUGANG'),
          _field('Endpoint', _endpoint, hint: 'https://<konto-id>.r2.cloudflarestorage.com'),
          _field('Bucket', _bucket, hint: 'dictula-inbox'),
          _field('Zugangsschlüssel-ID', _access),
          _field(
            'Geheimer Schlüssel',
            _secret,
            secret: true,
            help: 'Wird nur verschlüsselt auf diesem Handy gespeichert.',
          ),
        ],
      ),
      bottomNavigationBar: SafeArea(
        child: Padding(
          padding: const EdgeInsets.all(DictulaSpace.s4),
          child: FilledButton(
            onPressed: complete
                ? () async {
                    setState(() => _saving = true);
                    await widget.onSave(_config);
                    if (context.mounted) {
                      setState(() => _saving = false);
                      Navigator.of(context).maybePop();
                    }
                  }
                : null,
            child: const Text('Speichern'),
          ),
        ),
      ),
    );
  }
}
