/// Fehler-Banner (docs/design.md, Muster aus den Screens): Icon, fetter Titel, Hinweis.
library;

import 'package:flutter/material.dart';

import '../theme/theme.dart';

class ErrorBanner extends StatelessWidget {
  const ErrorBanner({super.key, required this.title, required this.text});
  final String title;
  final String text;

  @override
  Widget build(BuildContext context) {
    final s = Theme.of(context).colorScheme;
    final t = Theme.of(context).textTheme;
    return Container(
      padding: const EdgeInsets.all(DictulaSpace.s4),
      decoration: BoxDecoration(color: s.errorContainer, borderRadius: BorderRadius.circular(DictulaRadius.md)),
      child: Row(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Icon(Icons.error_outline_rounded, color: s.onErrorContainer),
          const SizedBox(width: DictulaSpace.s3),
          Expanded(
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(title, style: t.titleMedium?.copyWith(color: s.onErrorContainer)),
                const SizedBox(height: DictulaSpace.s1),
                Text(text, style: t.bodyMedium?.copyWith(color: s.onErrorContainer)),
              ],
            ),
          ),
        ],
      ),
    );
  }
}
