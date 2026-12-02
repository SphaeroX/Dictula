# Task_04: Button-State-Machine und LED-Muster

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_04.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Die Bedienlogik steht als tabellengetriebene, host-getestete State-Machine: Halten ≥ Haltezeit startet „Aufnahme“, Loslassen beendet sie, Kurzklick zeigt den Status. LEDs geben über nicht-blockierende Muster Rückmeldung.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_03 archiviert.
- **Relevantes Vorwissen:** `docs/architecture.md` (Abschnitt Entscheidungen → Bedienung). LED-Strom: Dauerlicht ~4 mA, daher Muster mit niedrigem Duty-Cycle.

## Umfang

**Gehört dazu:**

- `dictula_core/fsm`: Zustände mindestens IDLE, ARMED, RECORDING, FINALIZE; Debounce 25 ms; Haltezeit konfigurierbar (Default 1000 ms, Bereich 500–2000 ms); Kurzklick < 300 ms; Aufnahmen < 1 s gelten als verworfen; Nachlauf 250 ms nach Loslassen.
- Ereignis-Schnittstelle für spätere Aufnahme-Pipeline (z. B. `on_arm`, `on_record_start`, `on_record_stop`, `on_discard`, `on_short_click`).
- LED-Muster-Engine (zeitbasiert, nicht blockierend): Armed, Aufnahme (Puls), Gespeichert, Speicher voll, Akku schwach, Advertising, Sync, Fehler – laut Tabelle in der Architektur.
- Integration auf dem Gerät mit simuliertem Recorder (nur Log).

**Gehört nicht dazu:**

- Echte Audioaufnahme (Task_05/07), Sleep (Task_09).

## Umsetzungsschritte

1. Zustände, Ereignisse und Zeitkonstanten als Tabelle definieren (Code und `docs/`).
2. FSM in `dictula_core` implementieren, Zeit wird injiziert (keine Plattform-Uhr im Kern).
3. LED-Muster-Engine in `dictula_core` implementieren (liefert Soll-Zustände pro Zeitpunkt), Ausgabe über `dictula_hal`.
4. Button-ISR/Polling in der HAL an die FSM anbinden.
5. Am Gerät durchspielen: Kurzklick, kurzes Halten (< Haltezeit), langes Halten, Halten < 1 s nach Start, Prellen.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Tabellentests der FSM: jeder Übergang, Debounce, Grenzwerte der Haltezeit (genau an der Schwelle, knapp darunter/darüber), Kurzklick, verworfene Kurzaufnahme, Nachlauf.
- Tests der LED-Muster-Engine: erwartete Ein/Aus-Folgen über die Zeit für jedes Muster.

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Alle FSM- und LED-Tests in `tests/firmware/` grün.
- Am Gerät: 1 s Halten → Log „record start“ + Aufnahme-Muster; Loslassen → „record stop“; Kurzklick → Status-Muster (manuell bestätigt, im Task notiert).

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

- 2026-12-02: Firmware mit FSM und LED-Engine auf dem Board, Boot-Log `READY hold=1000 ms`. **Manueller Gerätetest (Kurzklick, kurzes Halten, 1 s Halten, Prellen) offen**, weil der Nutzer abwesend ist. Erwartete Logzeilen: `EV arm`, `EV record start`, `EV record stop dur=…`, `EV short click`, `EV discard`, `EV cancel`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** `button_fsm` (IDLE/ARMED/RECORDING/FINALIZE, Callback-Ereignisse ARM, SHORT_CLICK, CANCEL, RECORD_START, RECORD_STOP, DISCARD) und `led_pattern` (Hintergrund-Schleife + Einmal-Muster) im Kern, 22 Host-Tests. `main.c` tickt alle 5 ms und simuliert den Recorder per Log. Zusätzliche Ereignisse CANCEL und Muster DISCARDED/STATUS_OK, weil sonst „zu lang für Klick, zu kurz für Aufnahme“ und „verworfen“ keine Rückmeldung hätten. Manueller Gerätetest steht aus (Nutzer abwesend).
- **Learnings & Stolpersteine:** Eine noch nicht entprellte Loslass-Flanke kurz vor der Haltezeit darf die Aufnahme weder starten noch durch einen Glitch verhindern → `release_pending` in `button_fsm_tick`. Zeitvergleiche immer als `now - t` in `uint32_t` (Überlauf nach 49 Tagen getestet).
- **Wichtige Entscheidungen und ihre Gründe:** Mindestlänge gilt für die Druckdauer inkl. Pre-Roll (Audio ab Druckzeitpunkt). Nach Ende eines Einmal-Musters startet die Hintergrundschleife neu (deterministisch testbar).
- **Auswirkungen auf Folge-Tasks:** Task_07 hängt den echten Recorder an `on_button` in `main.c` (ARM = Pre-Roll-Start, RECORD_START, RECORD_STOP/DISCARD). Task_09: Der 5-ms-Polling-Loop muss im Sleep durch GPIO-Wake + Tick bei Bedarf ersetzt werden; die FSM braucht dazu nur Zeitstempel. Task_16 (App) stellt `button_fsm_set_hold_ms` über CONFIG ein.
- **Hinweise zu Tests und Befehlen:** `ctest --test-dir tests/firmware/build -R button_fsm|led_pattern`.
