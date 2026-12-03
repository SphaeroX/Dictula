// GENERIERT von tools/scripts/gen_design_tokens.py aus docs/design/tokens.json
// – nicht von Hand ändern.
// ignore_for_file: constant_identifier_names
library;

import 'package:flutter/painting.dart';

const Map<String, Color> tokenColorsLight = {
  'surface': Color(0xFFF7F8F8),
  'surface-container-low': Color(0xFFFFFFFF),
  'surface-container': Color(0xFFEFF1F1),
  'surface-container-high': Color(0xFFE6E9E9),
  'on-surface': Color(0xFF161A1B),
  'on-surface-variant': Color(0xFF4A5254),
  'outline': Color(0xFF737B7D),
  'outline-variant': Color(0xFFD3D8D9),
  'primary': Color(0xFF1F5E6A),
  'on-primary': Color(0xFFFFFFFF),
  'primary-container': Color(0xFFCDE7EC),
  'on-primary-container': Color(0xFF0B3A42),
  'error': Color(0xFFB3261E),
  'on-error': Color(0xFFFFFFFF),
  'error-container': Color(0xFFF9DEDC),
  'on-error-container': Color(0xFF410E0B),
  'record': Color(0xFFC62828),
  'inverse-surface': Color(0xFF2B3132),
  'inverse-on-surface': Color(0xFFEEF1F1),
  'inverse-primary': Color(0xFF8ACFDB),
  'status-device': Color(0xFF6E4700),
  'status-device-container': Color(0xFFFBEFD5),
  'status-synced': Color(0xFF1F4E8C),
  'status-synced-container': Color(0xFFDDE8F7),
  'status-transcribed': Color(0xFF4A3F8F),
  'status-transcribed-container': Color(0xFFE6E2F6),
  'status-uploaded': Color(0xFF1E6B3A),
  'status-uploaded-container': Color(0xFFDCEFE2),
  'scrim': Color(0x52000000),
};

const Map<String, Color> tokenColorsDark = {
  'surface': Color(0xFF111415),
  'surface-container-low': Color(0xFF171B1C),
  'surface-container': Color(0xFF1D2223),
  'surface-container-high': Color(0xFF262C2D),
  'on-surface': Color(0xFFE3E7E8),
  'on-surface-variant': Color(0xFFB3BCBE),
  'outline': Color(0xFF8A9395),
  'outline-variant': Color(0xFF3A4244),
  'primary': Color(0xFF8ACFDB),
  'on-primary': Color(0xFF00363F),
  'primary-container': Color(0xFF1C4D57),
  'on-primary-container': Color(0xFFCDEFF5),
  'error': Color(0xFFF2B8B5),
  'on-error': Color(0xFF601410),
  'error-container': Color(0xFF8C1D18),
  'on-error-container': Color(0xFFF9DEDC),
  'record': Color(0xFFFF6B6B),
  'inverse-surface': Color(0xFFE3E7E8),
  'inverse-on-surface': Color(0xFF1D2223),
  'inverse-primary': Color(0xFF1F5E6A),
  'status-device': Color(0xFFF2C46B),
  'status-device-container': Color(0xFF3A2E10),
  'status-synced': Color(0xFFA9C7F2),
  'status-synced-container': Color(0xFF1B2D47),
  'status-transcribed': Color(0xFFC9BFF5),
  'status-transcribed-container': Color(0xFF2E2850),
  'status-uploaded': Color(0xFF9AD8AE),
  'status-uploaded-container': Color(0xFF173726),
  'scrim': Color(0x99000000),
};

class TokenTextStyle {
  const TokenTextStyle(this.size, this.lineHeight, this.weight, this.letterSpacing);
  final double size, lineHeight, letterSpacing;
  final int weight;
}

const Map<String, TokenTextStyle> tokenType = {
  'time-display': TokenTextStyle(44.0, 52.0, 300, 0.0),
  'headline-small': TokenTextStyle(24.0, 32.0, 400, 0.0),
  'title-large': TokenTextStyle(22.0, 28.0, 400, 0.0),
  'title-medium': TokenTextStyle(16.0, 24.0, 500, 0.15),
  'body-large': TokenTextStyle(16.0, 24.0, 400, 0.0),
  'body-medium': TokenTextStyle(14.0, 20.0, 400, 0.0),
  'label-large': TokenTextStyle(14.0, 20.0, 500, 0.1),
  'label-medium': TokenTextStyle(12.0, 16.0, 500, 0.5),
  'body-small': TokenTextStyle(12.0, 16.0, 400, 0.4),
};

const double tokenSpace1 = 4.0;
const double tokenSpace2 = 8.0;
const double tokenSpace3 = 12.0;
const double tokenSpace4 = 16.0;
const double tokenSpace6 = 24.0;
const double tokenSpace8 = 32.0;
const double tokenRadiusSm = 8.0;
const double tokenRadiusMd = 12.0;
const double tokenRadiusLg = 28.0;
const double tokenRadiusFull = 999.0;

const double tokenStateHover = 0.08;
const double tokenStatePressed = 0.12;
const double tokenStateDisabledContent = 0.38;
const double tokenStateDisabledContainer = 0.12;
