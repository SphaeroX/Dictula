# Namenskonventionen und Best Practices

> Wann lesen: bei Benennung, Dateiorganisation, Commits und beim Anlegen neuer Komponenten.

## Namenskonventionen

- **C:** Dateien und Funktionen `snake_case`, öffentliche Symbole mit Modulpräfix (`dlog_append`, `proto_decode`, `fsm_step`); Makros/Konstanten `UPPER_SNAKE_CASE` mit Präfix (`DLOG_SECTOR_SIZE`).
- **ESP-IDF-Komponenten:** `firmware/components/<name>/` mit `include/<name>.h` als öffentlicher Header.
- **Python:** Module `snake_case`, CLI-Befehle als Unterbefehle von `dictula` (`dictula pull`, `dictula status`).
- **Dart:** Dateien `snake_case.dart`, Klassen `UpperCamelCase`.
- **Tests:** siehe `docs/testing.md`.

## Struktur und Organisation

- Plattformfreie Logik gehört nach `dictula_core`, alles Hardware-/IDF-Spezifische nach `dictula_hal` oder in die jeweilige Transport-/Audio-Komponente.
- Protokoll- und Flash-Format-Änderungen beginnen in der Spezifikation (`docs/protocol.md`, `docs/flash-format.md`) und den Testvektoren, dann im Code (C, Python, Dart).
- Architekturentscheidungen mit Tragweite als kurze ADR unter `docs/adr/NNNN-<titel>.md`.
- Hardware-Unterlagen bleiben unter `docs/hardware/` (Schaltplan `schematic.png`, Mechanik in `mechanics/`); die Platine ist final und wird nicht geändert.

## Best Practices (projektspezifisch)

- **Secrets:** R2-Zugangsdaten, Tokens oder Schlüssel nie im Repo (das Repo ist öffentlich). Lokale Werte in `.env` (ignoriert), Beispiele in `.env.example`.
- **Aufnahmen:** echte Sprachaufnahmen nie committen; Testvektoren nur mit synthetischen oder ausdrücklich freigegebenen Audiodaten.
- **Logging:** Firmware loggt nur über USB-Serial-JTAG; im Sleep-relevanten Code Logs sparsam (jede Ausgabe hält das Gerät wach).
- **Zeit:** Firmware rechnet intern mit `(boot_id, rtc_ms)`; Unix-Zeit ist immer als „geschätzt“ oder „synchronisiert“ markiert.

## Git

- Commit-Nachrichten: Conventional Commits (`feat(firmware): …`, `fix(app): …`, `docs: …`, `test(core): …`, `chore: …`); Scope = `firmware`, `core`, `cli`, `app`, `pipeline`, `docs`, `roadmap`.
- Branch-Strategie: `main` als Hauptlinie; Feature-Branches `task/NN-<kurztitel>` empfohlen.
- Remote: öffentliches GitHub-Repository.

---
Pflege: Bei neuen Konventionen oder Komponenten diese Datei sofort aktualisieren.
