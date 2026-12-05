# Task_21: App: Mehrfachauswahl, Teilen, Löschen und Ordner

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_21.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Mehrere Aufnahmen lassen sich markieren und gemeinsam teilen, löschen oder in einen Ordner verschieben; die Liste lässt sich nach Ordnern filtern.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_20 archiviert (Design abgenommen).
- **Relevantes Vorwissen:** Ablage ohne Datenbank, Zustand in Dateien neben der Aufnahme (`storage/recording_store.dart`, Task_13). Löschen eines Eintrags heute über `SyncController.deleteRecording`. Teilen über `share_plus` (mehrere Dateien möglich).

## Umfang

**Gehört dazu:**

- Ordner-Zuordnung je Aufnahme persistent (Vorschlag: Feld `folder` im JSON der Aufnahme oder eigene `folders.json`; Entscheidung im Task notieren). Ordnerliste anlegen/umbenennen/löschen (Löschen → Aufnahmen nach „Unsortiert“).
- Auswahlmodus, Sammelaktionen Teilen (Audio und/oder Transkript), Löschen (mit Bestätigung), Verschieben.
- Filter der Liste nach Ordner.
- Upload: Ordner im Frontmatter des Transkripts mitgeben, damit die Claude-Routine ihn sieht (`docs/cloud-setup.md` anpassen).

**Gehört nicht dazu:**

- Automatisches Sortieren (Task_23).

## Umsetzungsschritte

1. Tests für Ordner-Ablage (Store) schreiben, dann umsetzen.
2. Tests für Sammelaktionen (Controller), dann umsetzen.
3. Widget-Tests für Auswahlmodus und Filter, dann UI nach abgenommenem Design.
4. Doku (`docs/architecture.md`, `docs/design.md`, `docs/test-checklist.md`).

## Tests

- Store: Ordner zuordnen, umbenennen, löschen; übersteht Neustart.
- Sammel-Löschen/-Verschieben mehrerer Aufnahmen; Teilen übergibt alle Dateien.
- Widget: langes Drücken startet Auswahl, Zähler, Abbrechen, Filter-Chips.

## Akzeptanzkriterien

- Mehrere Aufnahmen gleichzeitig teilen, löschen und verschieben funktioniert (Widget-Tests).
- Ordner bleiben nach App-Neustart erhalten.
- Alle Tests grün, `flutter analyze` sauber.

## Offene Fragen / Annahmen

- Soll „Löschen“ auch die Kopie im R2-Bucket entfernen? Annahme: nein, nur lokal (offen, Nutzer fragen).

## Notizen zu diesem Task

- 2026-12-05: Nutzerwunsch ergänzt: Ein Ordner kann Notizen an ein anderes KI-Modell weitergeben. Umgesetzt als „Anweisung an Claude“ je Ordner (`ai_instruction` im Frontmatter, `pipeline/routine.md`).
- Tests: `tests/app/test/storage/library_test.dart` (10), `tests/app/test/ui/library_ui_test.dart` (6), Upload-Frontmatter und Erneut-senden (2). Insgesamt 213 grün.

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Ordner mit Zweck und Anweisung an Claude, Mehrfachauswahl mit Teilen, Verschieben und Löschen, Filter-Chips und Titel in der Liste. Die Ablage liegt in `library.json` und nicht im JSON der Aufnahme, weil Sync und CLI dieses Format teilen. Ohne Design-Abnahme (siehe Task_20).
- **Learnings & Stolpersteine:**
- **Wichtige Entscheidungen und ihre Gründe:**
- **Auswirkungen auf Folge-Tasks:** Task_23 ruft `LibraryController.applySuggestion` auf. Die Ordnerbeschreibung (`Folder.description`) ist der Kontext für die Sortierung. Der Titel im Detail-Screen ist noch nicht editierbar und gehört zu Task_23.
- **Hinweise zu Tests und Befehlen:** Widget-Tests mit Datei-I/O warten in einer Schleife auf den Zustand, statt feste Runden zu zählen.
