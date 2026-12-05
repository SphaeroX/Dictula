/// RecordingTile (docs/design.md): Leading-Kreis, Uhrzeit als Titel, Größe (+ „Zeit geschätzt“),
/// rechts Dauer über dem StatusChip.
library;

import 'package:flutter/material.dart';

import '../theme/theme.dart';
import 'status_chip.dart';

class RecordingTile extends StatelessWidget {
  const RecordingTile({
    super.key,
    required this.title,
    required this.meta,
    required this.duration,
    required this.chip,
    this.estimated = false,
    this.error = false,
    this.onTap,
    this.onLongPress,
    this.selected = false,
  });

  final String title;
  final String meta;
  final String duration;
  final StatusChip chip;
  final bool estimated;
  final bool error;
  final VoidCallback? onTap;

  /// Startet die Mehrfachauswahl (Task_21).
  final VoidCallback? onLongPress;

  /// Markiert in der Mehrfachauswahl: Haken statt Mikrofon, getönter Hintergrund.
  final bool selected;

  @override
  Widget build(BuildContext context) {
    final s = Theme.of(context).colorScheme;
    final t = Theme.of(context).textTheme;
    return Material(
      color: selected ? s.secondaryContainer : Colors.transparent,
      child: InkWell(
        onTap: onTap,
        onLongPress: onLongPress,
        child: ConstrainedBox(
          constraints: const BoxConstraints(minHeight: 72),
          child: Padding(
            padding: const EdgeInsets.symmetric(horizontal: DictulaSpace.s4, vertical: DictulaSpace.s3),
            child: Row(
              children: [
                Container(
                  width: 40,
                  height: 40,
                  decoration: BoxDecoration(
                    shape: BoxShape.circle,
                    color: selected ? s.primary : (error ? s.errorContainer : s.primaryContainer),
                  ),
                  child: Icon(
                    selected ? Icons.check_rounded : (error ? Icons.error_outline_rounded : Icons.mic_none_rounded),
                    size: 20,
                    color: selected ? s.onPrimary : (error ? s.onErrorContainer : s.onPrimaryContainer),
                  ),
                ),
                const SizedBox(width: DictulaSpace.s4),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(title, style: t.titleMedium, maxLines: 1, overflow: TextOverflow.ellipsis),
                      Wrap(
                        spacing: DictulaSpace.s2,
                        children: [
                          Text(meta, style: t.bodyMedium?.copyWith(color: s.onSurfaceVariant)),
                          if (estimated)
                            Text(
                              'Zeit geschätzt',
                              style: t.bodySmall?.copyWith(color: s.onSurfaceVariant, fontStyle: FontStyle.italic),
                            ),
                        ],
                      ),
                    ],
                  ),
                ),
                const SizedBox(width: DictulaSpace.s2),
                Column(
                  crossAxisAlignment: CrossAxisAlignment.end,
                  children: [
                    Text(duration, style: t.labelLarge?.copyWith(color: s.onSurfaceVariant)),
                    const SizedBox(height: DictulaSpace.s1),
                    chip,
                  ],
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }
}
