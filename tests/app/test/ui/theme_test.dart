// Theme stammt aus den abgenommenen Tokens (docs/design.md, docs/design/tokens.json).
import 'dart:convert';
import 'dart:io';

import 'package:dictula/ui/theme/theme.dart';
import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';

Color parse(String v) {
  final m = RegExp(r'rgba\((\d+),\s*(\d+),\s*(\d+),\s*([\d.]+)\)').firstMatch(v);
  if (m == null) return Color(int.parse('FF${v.substring(1)}', radix: 16));
  final a = (double.parse(m[4]!) * 255).round();
  return Color.fromARGB(a, int.parse(m[1]!), int.parse(m[2]!), int.parse(m[3]!));
}

double px(String v) => double.parse(v.replaceAll('px', ''));

void main() {
  final tokens = jsonDecode(File('../../docs/design/tokens.json').readAsStringSync()) as Map<String, dynamic>;
  final colors = (tokens['color']['tokens'] as List).cast<Map<String, dynamic>>();

  Color? schemeColor(ThemeData t, String name) {
    final s = t.colorScheme;
    final x = t.extension<DictulaColors>()!;
    return switch (name) {
      'surface' => s.surface,
      'surface-container-low' => s.surfaceContainerLow,
      'surface-container' => s.surfaceContainer,
      'surface-container-high' => s.surfaceContainerHigh,
      'on-surface' => s.onSurface,
      'on-surface-variant' => s.onSurfaceVariant,
      'outline' => s.outline,
      'outline-variant' => s.outlineVariant,
      'primary' => s.primary,
      'on-primary' => s.onPrimary,
      'primary-container' => s.primaryContainer,
      'on-primary-container' => s.onPrimaryContainer,
      'error' => s.error,
      'on-error' => s.onError,
      'error-container' => s.errorContainer,
      'on-error-container' => s.onErrorContainer,
      'inverse-surface' => s.inverseSurface,
      'inverse-on-surface' => s.onInverseSurface,
      'inverse-primary' => s.inversePrimary,
      'scrim' => s.scrim,
      'record' => x.record,
      'status-device' => x.statusDevice,
      'status-device-container' => x.statusDeviceContainer,
      'status-synced' => x.statusSynced,
      'status-synced-container' => x.statusSyncedContainer,
      'status-transcribed' => x.statusTranscribed,
      'status-transcribed-container' => x.statusTranscribedContainer,
      'status-uploaded' => x.statusUploaded,
      'status-uploaded-container' => x.statusUploadedContainer,
      _ => null,
    };
  }

  for (final mode in ['light', 'dark']) {
    test('alle Farb-Tokens im Theme ($mode)', () {
      final t = mode == 'light' ? DictulaTheme.light() : DictulaTheme.dark();
      expect(t.brightness, mode == 'light' ? Brightness.light : Brightness.dark);
      for (final c in colors) {
        final want = parse((c['value'] as Map)[mode] as String);
        expect(schemeColor(t, c['name'] as String), want, reason: '${c['name']} ($mode)');
      }
      expect(t.scaffoldBackgroundColor, t.colorScheme.surface);
    });
  }

  test('Typografie aus den Tokens', () {
    final t = DictulaTheme.light();
    final styles = ((tokens['type']['groups'] as List).first['styles'] as List).cast<Map<String, dynamic>>();
    final tt = t.textTheme;
    final byName = {
      'headline-small': tt.headlineSmall,
      'title-large': tt.titleLarge,
      'title-medium': tt.titleMedium,
      'body-large': tt.bodyLarge,
      'body-medium': tt.bodyMedium,
      'label-large': tt.labelLarge,
      'label-medium': tt.labelMedium,
      'body-small': tt.bodySmall,
      'time-display': DictulaTheme.timeDisplay,
    };
    for (final s in styles) {
      final st = byName[s['name']];
      expect(st, isNotNull, reason: s['name'] as String);
      expect(st!.fontSize, px(s['fontSize'] as String), reason: s['name'] as String);
      expect(st.height! * st.fontSize!, closeTo(px(s['lineHeight'] as String), 0.01));
      expect(st.fontWeight, FontWeight.values.firstWhere((w) => w.value == s['fontWeight']));
      expect(st.letterSpacing ?? 0, px((s['letterSpacing'] ?? '0px') as String));
    }
  });

  test('Abstände und Radien aus den Tokens', () {
    final sp = {for (final s in tokens['spacing']['tokens'] as List) s['name']: px(s['value'])};
    expect(
      [DictulaSpace.s1, DictulaSpace.s2, DictulaSpace.s3, DictulaSpace.s4, DictulaSpace.s6, DictulaSpace.s8],
      [
        sp['space-1'], sp['space-2'], sp['space-3'], sp['space-4'], sp['space-6'], sp['space-8'], //
      ],
    );
    final r = {for (final s in tokens['radius']['tokens'] as List) s['name']: px(s['value'])};
    expect(
      [DictulaRadius.sm, DictulaRadius.md, DictulaRadius.lg, DictulaRadius.full],
      [
        r['radius-sm'], r['radius-md'], r['radius-lg'], r['radius-full'], //
      ],
    );
  });
}
