/// Screen „Spracherkennung“ (Task_22): Modelle aus dem Katalog mit Größe und Status; laden,
/// als aktiv wählen, löschen. Gebaut aus bestehenden Komponenten (Karten, Buttons, Dialog).
library;

import 'package:flutter/material.dart';

import '../../transcribe/asr_models.dart';
import '../../transcribe/model_manager.dart';
import '../format.dart';
import '../theme/theme.dart';
import '../widgets/section_label.dart';

class SpeechSettingsScreen extends StatelessWidget {
  const SpeechSettingsScreen({
    super.key,
    required this.models,
    this.onChanged,
    this.footer,
    this.title = 'Spracherkennung',
    this.section = 'MODELL FÜR TRANSKRIPTE',
    this.hint = 'Alle Modelle laufen offline auf dem Handy. Ein Wechsel gilt für neue Aufnahmen.',
  });
  final AsrModels models;
  final String title;
  final String section;
  final String hint;

  /// Nach Laden oder Wechsel des aktiven Modells (Warteschlange neu starten).
  final VoidCallback? onChanged;

  /// Weitere Abschnitte (z. B. KI-Assistent, Task_23).
  final Widget? footer;

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(title: Text(title)),
      body: ListenableBuilder(
        listenable: models,
        builder: (context, _) => ListView(
          padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, 0, DictulaSpace.s4, DictulaSpace.s8),
          children: [
            SectionLabel(section),
            for (final s in models.catalog) ...[_card(context, s), const SizedBox(height: DictulaSpace.s3)],
            Text(
              hint,
              style: Theme.of(context).textTheme.bodySmall
                  ?.copyWith(color: Theme.of(context).colorScheme.onSurfaceVariant),
            ),
            ?footer,
          ],
        ),
      ),
    );
  }

  Widget _card(BuildContext context, AsrModelSpec s) {
    final t = Theme.of(context).textTheme;
    final c = Theme.of(context).colorScheme;
    final ready = models.isReady(s);
    final active = models.active.name == s.name;
    final p = models.progressOf(s);
    final err = models.errorOf(s);
    final status = active && ready
        ? 'Aktiv'
        : active
        ? 'Aktiv · noch nicht geladen'
        : ready
        ? 'Geladen'
        : 'Nicht geladen';
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(DictulaSpace.s4),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Expanded(child: Text(s.label, style: t.titleMedium)),
                if (ready && !active)
                  IconButton(
                    tooltip: 'Modell löschen',
                    icon: const Icon(Icons.delete_outline_rounded),
                    onPressed: () => _confirmDelete(context, s),
                  ),
              ],
            ),
            Text(
              '${s.summary} · ${formatSize(s.totalBytes)}',
              style: t.bodyMedium?.copyWith(color: c.onSurfaceVariant),
            ),
            const SizedBox(height: DictulaSpace.s1),
            Text(status, style: t.labelLarge?.copyWith(color: active ? c.primary : c.onSurfaceVariant)),
            if (p != null) ...[
              const SizedBox(height: DictulaSpace.s2),
              LinearProgressIndicator(value: p, minHeight: 4),
              const SizedBox(height: DictulaSpace.s1),
              Text('Wird geladen … ${(p * 100).round()} %', style: t.bodySmall),
            ],
            if (err != null && p == null) ...[
              const SizedBox(height: DictulaSpace.s1),
              Text('Laden fehlgeschlagen: ${downloadErrorText(err)}', style: t.bodySmall?.copyWith(color: c.error)),
            ],
            if (p == null && (!ready || !active)) ...[
              const SizedBox(height: DictulaSpace.s3),
              Row(
                children: [
                  if (!ready)
                    FilledButton(
                      onPressed: () async {
                        await models.load(s);
                        if (models.isReady(s)) onChanged?.call();
                      },
                      child: Text(err != null ? 'Erneut laden' : 'Laden'),
                    ),
                  if (ready && !active)
                    OutlinedButton(
                      onPressed: () async {
                        await models.select(s);
                        onChanged?.call();
                      },
                      child: const Text('Verwenden'),
                    ),
                  if (!ready && !active) ...[
                    const SizedBox(width: DictulaSpace.s2),
                    TextButton(
                      onPressed: () async {
                        await models.select(s);
                        onChanged?.call();
                      },
                      child: const Text('Als aktiv wählen'),
                    ),
                  ],
                ],
              ),
            ],
          ],
        ),
      ),
    );
  }

  Future<void> _confirmDelete(BuildContext context, AsrModelSpec s) async {
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: Text('${s.label} löschen?'),
        content: Text('Gibt ${formatSize(s.totalBytes)} frei. Das Modell kann später erneut geladen werden.'),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx, false), child: const Text('Abbrechen')),
          FilledButton(onPressed: () => Navigator.pop(ctx, true), child: const Text('Löschen')),
        ],
      ),
    );
    if (ok ?? false) await models.delete(s);
  }
}
