/// StatusChip (docs/design.md): 24 dp, radius-sm, Icon 16 dp + Wort; zeigt den weitesten Status.
library;

import 'package:flutter/material.dart';

import '../theme/theme.dart';

enum ChipKind { device, synced, transcribed, uploaded, error, busy }

class StatusChip extends StatelessWidget {
  const StatusChip(this.kind, this.label, {super.key});
  final ChipKind kind;
  final String label;

  @override
  Widget build(BuildContext context) {
    final s = Theme.of(context).colorScheme;
    final x = DictulaColors.of(context);
    final (fg, bg, icon) = switch (kind) {
      ChipKind.device => (x.statusDevice, x.statusDeviceContainer, Icons.memory_rounded),
      ChipKind.synced => (x.statusSynced, x.statusSyncedContainer, Icons.smartphone_rounded),
      ChipKind.transcribed => (x.statusTranscribed, x.statusTranscribedContainer, Icons.notes_rounded),
      ChipKind.uploaded => (x.statusUploaded, x.statusUploadedContainer, Icons.cloud_done_outlined),
      ChipKind.error => (s.onErrorContainer, s.errorContainer, Icons.error_outline_rounded),
      ChipKind.busy => (s.onSurfaceVariant, s.surfaceContainerHigh, null),
    };
    return Container(
      height: 24,
      padding: const EdgeInsets.symmetric(horizontal: DictulaSpace.s2),
      decoration: BoxDecoration(color: bg, borderRadius: BorderRadius.circular(DictulaRadius.sm)),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          if (icon != null)
            Icon(icon, size: 16, color: fg)
          else
            SizedBox.square(dimension: 12, child: CircularProgressIndicator(strokeWidth: 2, color: fg)),
          const SizedBox(width: DictulaSpace.s1),
          Text(label, style: Theme.of(context).textTheme.labelMedium?.copyWith(color: fg)),
        ],
      ),
    );
  }
}
