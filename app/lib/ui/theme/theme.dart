/// Zentrales Theme aus den abgenommenen Design-Tokens (docs/design.md).
/// Widgets nutzen nur Theme, [DictulaColors], [DictulaSpace], [DictulaRadius] – nie feste Werte.
library;

import 'package:flutter/material.dart';

import 'tokens.g.dart';

abstract final class DictulaSpace {
  static const double s1 = tokenSpace1;
  static const double s2 = tokenSpace2;
  static const double s3 = tokenSpace3;
  static const double s4 = tokenSpace4;
  static const double s6 = tokenSpace6;
  static const double s8 = tokenSpace8;
}

abstract final class DictulaRadius {
  static const double sm = tokenRadiusSm;
  static const double md = tokenRadiusMd;
  static const double lg = tokenRadiusLg;
  static const double full = tokenRadiusFull;
}

/// Farben ohne Gegenstück im M3-ColorScheme: Aufnahme-Rot und Statusfarben.
@immutable
class DictulaColors extends ThemeExtension<DictulaColors> {
  const DictulaColors({
    required this.record,
    required this.statusDevice,
    required this.statusDeviceContainer,
    required this.statusSynced,
    required this.statusSyncedContainer,
    required this.statusTranscribed,
    required this.statusTranscribedContainer,
    required this.statusUploaded,
    required this.statusUploadedContainer,
  });

  factory DictulaColors.fromTokens(Map<String, Color> c) => DictulaColors(
    record: c['record']!,
    statusDevice: c['status-device']!,
    statusDeviceContainer: c['status-device-container']!,
    statusSynced: c['status-synced']!,
    statusSyncedContainer: c['status-synced-container']!,
    statusTranscribed: c['status-transcribed']!,
    statusTranscribedContainer: c['status-transcribed-container']!,
    statusUploaded: c['status-uploaded']!,
    statusUploadedContainer: c['status-uploaded-container']!,
  );

  final Color record;
  final Color statusDevice, statusDeviceContainer;
  final Color statusSynced, statusSyncedContainer;
  final Color statusTranscribed, statusTranscribedContainer;
  final Color statusUploaded, statusUploadedContainer;

  static DictulaColors of(BuildContext context) => Theme.of(context).extension<DictulaColors>()!;

  @override
  DictulaColors copyWith() => this;

  @override
  DictulaColors lerp(DictulaColors? other, double t) => t < 0.5 || other == null ? this : other;
}

/// Systemschrift (docs/design.md: Roboto, keine eingebettete Schrift).
const String fontFamily = 'Roboto';

TextStyle _style(String name) {
  final s = tokenType[name]!;
  return TextStyle(
    fontFamily: fontFamily,
    fontSize: s.size,
    height: s.lineHeight / s.size,
    fontWeight: FontWeight.values.firstWhere((w) => w.value == s.weight),
    letterSpacing: s.letterSpacing,
  );
}

abstract final class DictulaTheme {
  /// Große Zeitanzeige im Player, tabellarische Ziffern.
  static final TextStyle timeDisplay = _style('time-display')
      .copyWith(fontFeatures: const [FontFeature.tabularFigures()]);

  static ThemeData light() => _build(Brightness.light, tokenColorsLight);
  static ThemeData dark() => _build(Brightness.dark, tokenColorsDark);

  static ThemeData _build(Brightness b, Map<String, Color> c) {
    final scheme = ColorScheme(
      brightness: b,
      primary: c['primary']!,
      onPrimary: c['on-primary']!,
      primaryContainer: c['primary-container']!,
      onPrimaryContainer: c['on-primary-container']!,
      secondary: c['primary']!,
      onSecondary: c['on-primary']!,
      secondaryContainer: c['primary-container']!,
      onSecondaryContainer: c['on-primary-container']!,
      error: c['error']!,
      onError: c['on-error']!,
      errorContainer: c['error-container']!,
      onErrorContainer: c['on-error-container']!,
      surface: c['surface']!,
      onSurface: c['on-surface']!,
      onSurfaceVariant: c['on-surface-variant']!,
      surfaceContainerLowest: c['surface-container-low']!,
      surfaceContainerLow: c['surface-container-low']!,
      surfaceContainer: c['surface-container']!,
      surfaceContainerHigh: c['surface-container-high']!,
      surfaceContainerHighest: c['surface-container-high']!,
      outline: c['outline']!,
      outlineVariant: c['outline-variant']!,
      inverseSurface: c['inverse-surface']!,
      onInverseSurface: c['inverse-on-surface']!,
      inversePrimary: c['inverse-primary']!,
      scrim: c['scrim']!,
      shadow: const Color(0xFF000000),
      surfaceTint: const Color(0x00000000),
    );
    final text = TextTheme(
      headlineSmall: _style('headline-small'),
      titleLarge: _style('title-large'),
      titleMedium: _style('title-medium'),
      bodyLarge: _style('body-large'),
      bodyMedium: _style('body-medium'),
      bodySmall: _style('body-small'),
      labelLarge: _style('label-large'),
      labelMedium: _style('label-medium'),
    ).apply(bodyColor: scheme.onSurface, displayColor: scheme.onSurface);
    final pill = WidgetStatePropertyAll<OutlinedBorder>(const StadiumBorder());
    const buttonSize = WidgetStatePropertyAll<Size>(Size(64, 40));
    final label = WidgetStatePropertyAll<TextStyle?>(text.labelLarge);
    final sm = RoundedRectangleBorder(borderRadius: BorderRadius.circular(DictulaRadius.sm));

    return ThemeData(
      useMaterial3: true,
      fontFamily: fontFamily,
      brightness: b,
      colorScheme: scheme,
      textTheme: text,
      scaffoldBackgroundColor: scheme.surface,
      extensions: [DictulaColors.fromTokens(c)],
      appBarTheme: AppBarTheme(
        backgroundColor: scheme.surface,
        foregroundColor: scheme.onSurface,
        surfaceTintColor: const Color(0x00000000),
        elevation: 0,
        scrolledUnderElevation: 0,
        titleTextStyle: text.titleLarge,
      ),
      filledButtonTheme: FilledButtonThemeData(
        style: ButtonStyle(shape: pill, minimumSize: buttonSize, textStyle: label),
      ),
      outlinedButtonTheme: OutlinedButtonThemeData(
        style: ButtonStyle(
          shape: pill,
          minimumSize: buttonSize,
          textStyle: label,
          side: WidgetStatePropertyAll(BorderSide(color: scheme.outline)),
        ),
      ),
      textButtonTheme: TextButtonThemeData(
        style: ButtonStyle(shape: pill, minimumSize: buttonSize, textStyle: label),
      ),
      floatingActionButtonTheme: FloatingActionButtonThemeData(
        backgroundColor: scheme.primaryContainer,
        foregroundColor: scheme.onPrimaryContainer,
        elevation: 0,
        extendedTextStyle: text.labelLarge,
      ),
      cardTheme: CardThemeData(
        color: scheme.surfaceContainerLow,
        elevation: 0,
        margin: EdgeInsets.zero,
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(DictulaRadius.md)),
      ),
      dividerTheme: DividerThemeData(color: scheme.outlineVariant, thickness: 1, space: 1),
      listTileTheme: ListTileThemeData(
        contentPadding: const EdgeInsets.symmetric(horizontal: DictulaSpace.s4),
        minVerticalPadding: DictulaSpace.s3,
        titleTextStyle: text.titleMedium,
        subtitleTextStyle: text.bodyMedium?.copyWith(color: scheme.onSurfaceVariant),
      ),
      progressIndicatorTheme: ProgressIndicatorThemeData(
        color: scheme.primary,
        linearTrackColor: scheme.primaryContainer,
        linearMinHeight: 4,
        borderRadius: BorderRadius.circular(DictulaRadius.full),
        // ignore: deprecated_member_use
        year2023: true, // durchgehende 4-dp-Leiste wie im Entwurf (ohne Lücke und Endpunkt)
      ),
      inputDecorationTheme: InputDecorationTheme(
        filled: true,
        fillColor: scheme.surfaceContainer,
        border: OutlineInputBorder(
          borderRadius: BorderRadius.circular(DictulaRadius.sm),
          borderSide: BorderSide(color: scheme.outline),
        ),
        enabledBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(DictulaRadius.sm),
          borderSide: BorderSide(color: scheme.outline),
        ),
        focusedBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(DictulaRadius.sm),
          borderSide: BorderSide(color: scheme.primary, width: 2),
        ),
        errorBorder: OutlineInputBorder(
          borderRadius: BorderRadius.circular(DictulaRadius.sm),
          borderSide: BorderSide(color: scheme.error, width: 2),
        ),
      ),
      snackBarTheme: SnackBarThemeData(
        behavior: SnackBarBehavior.floating,
        backgroundColor: scheme.inverseSurface,
        contentTextStyle: text.bodyMedium?.copyWith(color: scheme.onInverseSurface),
        actionTextColor: scheme.inversePrimary,
        shape: sm,
        elevation: 2,
      ),
      dialogTheme: DialogThemeData(
        backgroundColor: scheme.surfaceContainerHigh,
        surfaceTintColor: const Color(0x00000000),
        shape: RoundedRectangleBorder(borderRadius: BorderRadius.circular(DictulaRadius.lg)),
        elevation: 3,
        titleTextStyle: text.titleLarge,
        contentTextStyle: text.bodyMedium?.copyWith(color: scheme.onSurfaceVariant),
      ),
    );
  }
}
