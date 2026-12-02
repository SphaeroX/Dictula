# Task_13: App: Aufnahmeliste und Sync

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_13.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Die App zeigt alle Aufnahmen und synchronisiert sie zuverlässig und fortsetzbar vom Gerät aufs Handy, auch im Hintergrund. Erst nach erfolgreichem Speichern bestätigt sie per `COMMIT`, sodass das Gerät den Platz freigeben darf.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_12 archiviert.
- **Relevantes Vorwissen:** Abgenommenes Design: `Roadmap/README.md`, Abschnitt "Design-Referenz", und `docs/design.md`. Gestaltungswerte nur aus den zentralen Design-Tokens. Protokoll `LIST/READ/COMMIT`, Ogg-Opus-Verpackung wie im CLI (Task_08).

## Umfang

**Gehört dazu:**

- Lokale Datenhaltung (Datenbank für Metadaten + Audiodateien im App-Speicher).
- Sync-Engine: LIST → READ (fortsetzbar per Offset) → Datei + CRC prüfen → COMMIT; Wiederaufnahme nach Abbruch.
- Foreground Service für Sync im Hintergrund (Android), Auto-Sync bei Verbindung.
- Aufnahmelisten-Screen laut Entwurf inkl. Status, Fortschritt, Leer- und Fehlerzustand, Speicherfüllstand.
- Zeitkorrektur der Aufnahmen anhand der Zeitbasis.
- Durchsatz-Messung am Zielhandy.

**Gehört nicht dazu:**

- Player und Detail (Task_14).
- Transkription/Upload (Task_17/18).

## Umsetzungsschritte

1. Datenmodell und Speicherung anlegen.
2. Sync-Engine testgetrieben gegen Fake-Transport implementieren.
3. Ogg-Opus-Verpackung in Dart (identisch zum CLI, gegen gemeinsame Referenzdatei testen).
4. Foreground Service und Auto-Sync.
5. Listen-Screen implementieren.
6. Am Handy: 30 min Aufnahmen synchronisieren, Durchsatz notieren, Abbruch (Bluetooth aus) und Fortsetzen.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Sync-Engine: Normalfall, Abbruch mitten in READ, CRC-Fehler, COMMIT erst nach Persistenz, bereits synchronisierte Aufnahmen werden übersprungen.
- Ogg-Opus-Ausgabe byte-gleich zur Referenzdatei aus `tests/vectors/`.
- Widget-Tests der Liste (leer, mit Einträgen, Fortschritt, Fehler).

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Alle Aufnahmen landen abspielbar auf dem Handy; das Gerät zeigt sie danach als SYNCED.
- Abbruch und Fortsetzen ohne doppelte oder kaputte Dateien.
- Durchsatz am Zielhandy gemessen und in `Roadmap/README.md` notiert.
- Liste stimmt mit dem abgenommenen Entwurf überein (Screenshot-Abgleich).
- Alle Tests grün.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

<!-- ERKENNTNISSE-OFFEN: Vor der Archivierung ausfüllen und diese Zeile löschen. -->

Vor der Archivierung vom Agenten auszufüllen. Schreibe so, dass ein Agent, der diesen Task nie gesehen hat, davon bei späteren Tasks profitiert:

- **Umgesetzt (und Abweichungen vom Plan):**
- **Learnings & Stolpersteine:**
- **Wichtige Entscheidungen und ihre Gründe:**
- **Auswirkungen auf Folge-Tasks:**
- **Hinweise zu Tests und Befehlen:**
