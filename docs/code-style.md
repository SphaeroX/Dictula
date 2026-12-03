# Code-Styling und Formatierung

> Wann lesen: vor dem Schreiben, Ändern oder Formatieren von Code.

## Werkzeuge

| Bereich | Formatter | Linter | Konfiguration |
|---|---|---|---|
| C (Firmware, Host-Tests) | `clang-format -i <dateien>` | Compiler-Warnungen (`-Wall -Wextra -Werror` im Host-Build) | `.clang-format` |
| Python | `uv run ruff format .` | `uv run ruff check .` | `pyproject.toml` |
| Dart/Flutter | `dart format .` | `flutter analyze` | `app/analysis_options.yaml`, `tests/app/analysis_options.yaml` (flutter_lints, Zeilenbreite 120) |

Die Regeln in den Konfigurationsdateien sind maßgeblich und werden hier nicht wiederholt.

## Verbindlich

- **C-Kern:** `dictula_core` enthält keine ESP-IDF-, FreeRTOS- oder Hardware-Includes; Abhängigkeiten werden über Interfaces/Funktionszeiger injiziert.
- **C allgemein:** keine dynamische Speicherallokation im Audio-Hot-Path (Capture → Encode → Write); keine Floats im DSP-Pfad (C3 hat keine FPU).
- **C allgemein:** Fixed-Width-Typen (`uint32_t` usw.) für alles, was auf Flash oder über das Protokoll geht; Byte-Reihenfolge explizit (Little Endian) serialisieren, nie Structs roh kopieren.
- **Python:** Typannotationen für öffentliche Funktionen.
- **Dart:** Gestaltungswerte nur aus den zentralen Design-Tokens (`docs/design.md`): Farben über `Theme.of(context).colorScheme` bzw. `DictulaColors.of(context)`, Abstände `DictulaSpace`, Radien `DictulaRadius`. `tokens.g.dart` ist generiert.

## Empfehlung

- Kleine, fokussierte Module; eine Datei pro Kernbaustein (`dlog`, `proto`, `fsm`, `timebase`, `battery_model`).
- Kommentare erklären das Warum (z. B. Datenblatt-Timings mit Quelle), nicht das Was.

---
Pflege: Bei Änderungen an Stil- oder Tool-Regeln diese Datei sofort aktualisieren.
