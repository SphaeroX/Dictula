/// Task_28: Schalter „Rauschen vor dem Transkript entfernen“ (Screen „Spracherkennung“, Fußteil).
/// Bestehende Komponenten (`SwitchListTile` in einer Karte, docs/design.md).
library;

import 'package:flutter/material.dart';

import '../../transcribe/denoise_settings.dart';
import '../theme/theme.dart';
import '../widgets/section_label.dart';

class DenoiseTile extends StatelessWidget {
  const DenoiseTile({super.key, required this.settings, this.onChanged});
  final DenoiseSettings settings;

  /// Nach dem Umschalten (z. B. Warteschlange neu starten).
  final VoidCallback? onChanged;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final c = Theme.of(context).colorScheme;
    return ListenableBuilder(
      listenable: settings,
      builder: (context, _) {
        final p = settings.progress;
        final err = settings.error;
        return Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            const SectionLabel('VORVERARBEITUNG'),
            Card(
              margin: EdgeInsets.zero,
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  SwitchListTile(
                    title: const Text('Rauschen vor dem Transkript entfernen'),
                    subtitle: Text(
                      p != null
                          ? 'Modell wird geladen … ${(p * 100).round()} %'
                          : 'Nur bei lauter Umgebung, das Original bleibt unverändert',
                    ),
                    value: settings.enabled,
                    onChanged: p != null
                        ? null
                        : (v) async {
                            await settings.setEnabled(v);
                            onChanged?.call();
                          },
                  ),
                  Padding(
                    padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, 0, DictulaSpace.s4, DictulaSpace.s3),
                    child: Text(
                      err != null
                          ? 'Laden fehlgeschlagen ($err). Bitte mit Internet erneut einschalten.'
                          : 'Hilft bei Wind, Verkehr oder Lüfter. In ruhiger Umgebung wird nichts verändert. '
                                'Lädt einmalig 8,8 MB.',
                      style: t.bodySmall?.copyWith(color: err != null ? c.error : c.onSurfaceVariant),
                    ),
                  ),
                ],
              ),
            ),
          ],
        );
      },
    );
  }
}
