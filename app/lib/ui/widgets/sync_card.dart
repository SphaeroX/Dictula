/// SyncProgress-Karte (docs/design.md): Kopfzeile was/wie viel, 4-dp-Leiste, Fußzeile Bytes/Restzeit.
library;

import 'package:flutter/material.dart';

import '../theme/theme.dart';

class SyncCard extends StatelessWidget {
  const SyncCard({super.key, required this.title, required this.value, required this.subtitle, this.trailing});

  final String title;

  /// 0…1 oder null = unbestimmt.
  final double? value;
  final String subtitle;
  final String? trailing;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final s = Theme.of(context).colorScheme;
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(DictulaSpace.s4),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Row(
              children: [
                Expanded(child: Text(title, style: t.titleMedium)),
                if (trailing != null) Text(trailing!, style: t.labelLarge?.copyWith(color: s.onSurfaceVariant)),
              ],
            ),
            const SizedBox(height: DictulaSpace.s3),
            LinearProgressIndicator(value: value),
            const SizedBox(height: DictulaSpace.s2),
            Text(subtitle, style: t.bodySmall?.copyWith(color: s.onSurfaceVariant)),
          ],
        ),
      ),
    );
  }
}
