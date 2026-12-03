/// Abschnittskopf in Großbuchstaben (HEUTE, STATUS, DETAILS …).
library;

import 'package:flutter/material.dart';

import '../theme/theme.dart';

class SectionLabel extends StatelessWidget {
  const SectionLabel(this.text, {super.key});
  final String text;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final s = Theme.of(context).colorScheme;
    return Padding(
      padding: const EdgeInsets.fromLTRB(DictulaSpace.s1, DictulaSpace.s4, 0, DictulaSpace.s2),
      child: Text(text, style: t.labelMedium?.copyWith(color: s.onSurfaceVariant)),
    );
  }
}
