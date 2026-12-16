# Dictula

Taschen-Diktiergerät auf ESP32-C3 (Firmware in C mit ESP-IDF), Python-CLI als Referenz-Client und Flutter-Android-App mit on-device Transkription und Upload nach Cloudflare R2 für eine Claude-Routine. Monorepo: `firmware/`, `tools/dictula_cli/`, `app/`, Tests ausschließlich unter `tests/`.

## Oberste Regeln

1. **Test-Driven Development ist Pflicht.** Immer zuerst einen fehlschlagenden Test schreiben (Unity/CTest für den Firmware-Kern, pytest für das CLI, flutter_test für die App), dann den minimalen Code, dann refaktorieren (Red, Green, Refactor). Kein Produktivcode ohne vorher fehlschlagenden Test. Bugfixes beginnen mit einem Test, der den Fehler reproduziert.
   - Bestehende Tests nie ändern, löschen oder abschwächen, um Grün zu erreichen. Schlägt ein Test fehl, wird die Implementierung korrigiert. Ist der Test selbst falsch, begründen und Freigabe einholen.
   - Reparaturbudget: höchstens 3 Versuche pro fehlschlagendem Test, danach anhalten und berichten (welche Tests, was versucht, Vermutung zur Ursache).
   - Führe zuerst die Tests aus, die zur Änderung gehören (Zuordnung in `docs/testing.md`); alle Suiten nur bei Änderungen an Protokoll, Flash-Format oder `tests/vectors/`.
   - Hardwareabhängiges Verhalten, das sich nicht auf dem Host testen lässt, am Gerät prüfen und das Ergebnis im Task protokollieren.
2. **Dokumentation aktuell halten.** Ändert sich Tech-Stack, Architektur, Pin-Nutzung, Protokoll, Flash-Format, Konventionen, Code-Style oder Testing, aktualisiere sofort im selben Arbeitsschritt die passende Datei in `docs/`. Eine Aufgabe ist erst erledigt, wenn `docs/` stimmt.
3. **Umgebung.** Python läuft ausschließlich über die projektlokale `.venv` mit `uv` (`uv sync`, `uv run …`); nie global installieren, nie ohne `.venv` ausführen. Firmware nur mit ESP-IDF (`idf.py`), Version laut `docs/architecture.md`. Flutter/Dart mit dem installierten SDK; Abhängigkeiten nur über `flutter pub`.
4. **Komplexe Aufgaben laufen über die Roadmap.** Prüfe vor jeder neuen Aufgabe, wie groß sie ist.
   - **Komplex** (neues Feature, Änderung über mehrere Module oder viele Dateien, Architektur- oder Schnittstellenänderung, mehrere Arbeitsschritte, unklare Anforderungen): Nicht direkt umsetzen. Zuerst einen Task in `Roadmap/Tasks/` anlegen, nach den Regeln in `Roadmap/AGENTS.md`, und erst dann abarbeiten.
   - **Einfach** (Bugfix an einer Stelle, kleine Anpassung in wenigen Dateien, Tippfehler, Konfigurationsdetail, Doku-Korrektur): Direkt umsetzen, ohne Task. TDD und Doku-Pflege gelten trotzdem.
   - Im Zweifel kurz beim Nutzer nachfragen, ob ein Task angelegt werden soll.

## Roadmap

Arbeit an Roadmap-Tasks richtet sich nach [Roadmap/AGENTS.md](Roadmap/AGENTS.md). Die aktuellen Task-Dateien liegen in `Roadmap/Tasks/`; der nächste Task ist der mit der kleinsten Nummer (eine `RUN_`-Datei ist der laufende Task).

## Befehle

```bash
uv sync                                          # Python-Dev-Umgebung (.venv)
uv run pytest                                    # CLI-Tests
uv run dictula dump-pcm --port COM5 --seconds 10 --out x.wav   # Mikrofon-Mitschnitt (Gerät per USB)
uv run dictula pull --port COM5 --out recordings   # Aufnahmen holen (Ogg Opus + JSON), auf dem Gerät als synchronisiert markieren
uv run dictula ota firmware/build/dictula.bin --port COM5   # Firmware-Update über das Protokoll (USB/BLE)
uv run dictula flash-inspect karte.img            # Kartenabbild der Hardware V2 lesen (Flash-Format 3)
uv run dictula r2 inbox                          # offene Transkripte im R2-Bucket (DICTULA_R2_* in der Shell)
uv run ruff check . && uv run ruff format --check .   # Python Lint/Format prüfen
cmake -S tests/firmware -B tests/firmware/build -G Ninja && cmake --build tests/firmware/build && ctest --test-dir tests/firmware/build --output-on-failure   # Firmware-Kern (ab Task_03)
cd firmware; ..\tools\scripts\idf.ps1 build     # Firmware bauen (PowerShell-Wrapper, setzt ESP-IDF v6.1.1 + Python 3.12)
cd firmware; ..\tools\scripts\idf.ps1 -B build_v2 -D SDKCONFIG=sdkconfig.v2 build   # Hardware V2 (ESP32-C6), erstes Mal vorher set-target esp32c6
cd firmware; ..\tools\scripts\idf.ps1 -p COM5 flash   # Flashen über USB-Serial-JTAG; Log: tools/scripts/serial_capture.py (docs/testing.md)
uv run clang-format --dry-run --Werror <dateien>    # C-Format prüfen
cd tests/app && flutter test                     # App-Tests
cd app && flutter analyze && dart format --set-exit-if-changed .   # App Lint/Format
```

Gezielte Einzeltests und weitere Befehle: `docs/testing.md`.

## Dokumentation (bei Bedarf laden)

Lies nur die Dateien, die für deine aktuelle Aufgabe relevant sind:

- [docs/architecture.md](docs/architecture.md) – Lies das vor Strukturänderungen, neuen Komponenten oder Abhängigkeiten und bevor du Pins, Codec, Speicher, Transfer oder Sleep anfasst. Stack, Hardware-Pinout, Entscheidungen, Kennzahlen.
- [docs/testing.md](docs/testing.md) – Lies das, bevor du Tests schreibst oder ausführst. Suiten, Befehle, Fertig-Kriterien.
- [docs/code-style.md](docs/code-style.md) – Lies das vor dem Schreiben oder Formatieren von Code.
- [docs/conventions.md](docs/conventions.md) – Lies das bei Benennung, neuen Komponenten, Secrets und Commits.
- [docs/project-brief.md](docs/project-brief.md) – Lies das, wenn Ziel, Umfang oder Nicht-Ziele unklar sind.
- [docs/hardware/README.md](docs/hardware/README.md) – Lies das, wenn du Schaltplan, Gehäuse oder Platinenmaße brauchst.
- [docs/hardware/v2/README.md](docs/hardware/v2/README.md) – Lies das, bevor du an der Hardware V2 arbeitest (Anforderungen, Entscheidungen, Konzept, Stückliste, Pin-Entwurf).
- [docs/design.md](docs/design.md) – Lies das, bevor du an der Oberfläche der App arbeitest (abgenommene Tokens, Komponenten, Screens).
- [docs/flash-format.md](docs/flash-format.md) – Lies das, bevor du den Aufnahmespeicher (`dlog`) oder das Auslesen anfasst.
- [docs/protocol.md](docs/protocol.md) – Lies das, bevor du Protokoll, Zeitbasis, einen Transport (USB/BLE) oder die Gegenseite in CLI/App anfasst.
- [docs/test-checklist.md](docs/test-checklist.md) – Lies das, wenn Hardware- oder Handy-Prüfungen anstehen (offene Tests des Nutzers).
- [docs/cloud-setup.md](docs/cloud-setup.md) – Lies das, bevor du Upload, Bucket-Layout oder die Claude-Routine (`pipeline/routine.md`) anfasst.
- [docs/release.md](docs/release.md) – Lies das, bevor du ein App-Release baust oder Workflow bzw. Android-Signatur änderst (Secrets, Tags, Schlüssel).
- `docs/adr/` – Architekturentscheidungen (z. B. 0001 R2-Upload).
- `docs/research/` – Theorie-Aufarbeitungen der Research-Tasks; lesen, bevor du das jeweilige Modul änderst.
- [Roadmap/AGENTS.md](Roadmap/AGENTS.md) – Lies das, bevor du einen Task anlegst oder abarbeitest.

## Grenzen

- Die gefertigte Hardware V1 ist final: keine Vorschläge oder Aufgaben, die Änderungen an ihr voraussetzen. Eine zweite Generation (V2) wird auf Wunsch des Nutzers (2026-12-15) daneben geplant, nur über die Roadmap (Task_29 ff.) und unter `docs/hardware/v2/`; die Firmware muss V1 weiter unterstützen.
- Das Repository ist öffentlich: nie Secrets (R2-Keys, Tokens), `.env`-Dateien oder echte Sprachaufnahmen committen.
- Konsole/Logs nur über USB-Serial-JTAG; GPIO20/21 sind Flash-Pins, nie als UART konfigurieren.
- Protokoll- und Flash-Format-Änderungen nur zusammen mit Spezifikation und Testvektoren in allen drei Sprachen.
- Keine neuen Abhängigkeiten (IDF-Komponenten, Python-, Dart-Pakete) ohne kurze Begründung im Task bzw. in `docs/architecture.md`.
