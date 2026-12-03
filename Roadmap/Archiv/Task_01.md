# Task_01: Design-System festlegen (Abnahme)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt, insbesondere den Abschnitt "Design-Abnahme".
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_01.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendetwas erstellt** wird.

**Typ: Design-Abnahme** – Dieser Task schreibt keinen Anwendungscode. Er ist erst fertig, wenn der Nutzer das Design ausdrücklich abgenommen hat.

## Ziel

Für die Android-App liegt ein verbindliches Design-System als Claude-Design-Artefakt vor und ist vom Nutzer abgenommen. Alle späteren App-Tasks bauen darauf auf, damit die Oberfläche durchgängig wirkt.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Keine.
- **Vorgaben aus dem Interview:** Anmutung „ruhig & werkzeughaft“ (Referenz: Google Recorder, Things – viel Weißraum, klare Listen, eine Akzentfarbe, nichts Verspieltes). Hell und dunkel, folgt der Android-Systemeinstellung. Plattform: nur Android-Smartphone (Flutter, Material 3 als technische Basis). Abnahme durch den Nutzer im Chat. Sprache der Oberfläche: Deutsch.

## Umfang

**Gehört dazu:**

- Farben (hell + dunkel) inkl. einer Akzentfarbe und Statusfarben für: auf dem Gerät, synchronisiert, transkribiert, hochgeladen, Fehler.
- Typografie, Abstände, Radien, Schatten/Elevation, Icon-Stil.
- Grundkomponenten mit Zuständen (default, pressed, focus, disabled, Fehler): Buttons, Listeneintrag einer Aufnahme, Status-Chip, Fortschrittsanzeige (Sync/Upload), Player-Leiste, Eingabefeld, Schalter/Segment-Control, Dialog, Snackbar, App-Bar/Navigation.
- Kontraste mindestens WCAG AA.

**Gehört nicht dazu:**

- Anwendungscode jeder Art, auch keine Theme- oder Token-Datei im Code (das übernimmt der erste Code-Task).

- Konkrete Screens (Task_02 und Task_15).

## Umsetzungsschritte

1. Das Design als Claude-Design-Artefakt anlegen: Artifact-Tool mit `action: "quickstart"` aufrufen (für das Design-System `intent: "other"`) und den dort genannten Typ verwenden. Ohne Artifact-Tool eine eigenständige HTML-Datei unter `docs/design/` anlegen.
- Komponenten so anlegen, dass sie sich 1:1 auf Flutter Material 3 (`ThemeData`, `ColorScheme`) abbilden lassen; Token-Namen entsprechend wählen.
- Hell- und Dunkel-Variante nebeneinander zeigen, inklusive der Statusfarben auf beiden Hintergründen.
- Dem Nutzer den Link nennen, die wichtigsten Entscheidungen kurz erklären und ausdrücklich um Abnahme oder Änderungswünsche bitten.
- Änderungswünsche am selben Artefakt umsetzen und erneut vorlegen, bis der Nutzer ausdrücklich zustimmt.
- Abnahme unten im Abschnitt "Abnahme" dokumentieren, Link und Stand in `Roadmap/README.md` unter "Design-Referenz" eintragen, die abgenommenen Werte in `docs/design.md` festhalten.

## Abnahme

Ersetzt bei diesem Task die automatisierten Tests. Erst ausfüllen, wenn der Nutzer ausdrücklich zugestimmt hat; der Agent erklärt das Design nie selbst für abgenommen.

- **Abgenommen am:** 2026-12-03
- **Artefakt (Link/Pfad, Stand):** https://claude.ai/artifact/FZRB2zEAxE3FTC3CgxK2z6 (Version 2)
- **Zustimmung des Nutzers (wörtlich):** „Sieht alles gut aus mach weiter“ (Antwort auf die Zusammenfassung mit beiden Design-Links und der Frage nach Abnahme)
- **Änderungen gegenüber dem ersten Entwurf:** keine. Tokens als `docs/design/tokens.json` im Repo.

## Akzeptanzkriterien

- Das Artefakt enthält alle unter „Gehört dazu“ genannten Teile in Hell und Dunkel.
- `docs/design.md` listet alle Tokens mit Namen und Werten (Farben hell/dunkel, Typo-Skala, Abstände, Radien) und alle Komponenten.
- Der Nutzer hat das Design ausdrücklich abgenommen; der Abschnitt "Abnahme" ist vollständig ausgefüllt.
- `Roadmap/README.md` (Abschnitt "Design-Referenz") und `docs/design.md` enthalten den abgenommenen Stand.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

- 2026-12-02: Erster Entwurf als Artefakt vom Typ „Design System“ veröffentlicht: https://claude.ai/artifact/FZRB2zEAxE3FTC3CgxK2z6 (Version 2). Inhalt: 29 Farb-Tokens hell/dunkel (M3-`ColorScheme`-Namen + 8 Status-Tokens + `record`), Roboto-M3-Typoskala + `time-display`, Abstände 4–32 px, Radien 8/12/28/full, zwei Schatten, State-Opacities, 10 Komponenten (Button, StatusChip, RecordingTile, SyncProgress, PlayerBar, TextField, Switch/Segmented, Dialog, Snackbar, AppBar + Geräte-Pille) mit Zuständen, jeweils hell und dunkel nebeneinander. Kontraste per Skript geprüft (alle Textpaare ≥ 5,3:1, outline ≥ 4,1:1).
- **Abnahme offen.** Der Nutzer war beim Erstellen nicht da und hat angeordnet, die Tasks selbständig weiterzuarbeiten. Deshalb wurde die Datei zurück in `Task_01.md` umbenannt (wartet auf Abnahme) und mit den Firmware-Tasks (ab Task_03, ohne UI-Bezug) fortgefahren. Task_02 baut auf diesem Entwurf auf und wird nach der Abnahme bearbeitet.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitte "Design-Abnahme" und "Abschluss- und Archivierungs-Workflow".

- [x] Design vom Nutzer ausdrücklich abgenommen, Abschnitt "Abnahme" ausgefüllt
- [x] `Roadmap/README.md` (Design-Referenz) und `docs/design.md` aktualisiert
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks geprüft: UI-Tasks verweisen auf das abgenommene Design
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Design-System-Artefakt mit 29 Farb-Tokens hell/dunkel, Roboto-M3-Skala, Abständen, Radien, Schatten, Zustands-Deckkräften und 10 Komponenten; Werte in `docs/design.md` und `docs/design/tokens.json`. Abnahme kam erst nach den Firmware-Tasks (Nutzer war abwesend).
- **Wichtige Design-Entscheidungen und ihre Gründe:** Petrol als einzige Akzentfarbe (ruhig, nicht verspielt), Rot exklusiv für „nimmt auf“, Roboto statt eingebetteter Schrift (keine Abhängigkeit, Android-nativ), M3-Namen für 1:1-Abbildung in Flutter.
- **Was der Nutzer ausdrücklich wollte oder abgelehnt hat:** Vorgabe „ruhig & werkzeughaft“, hell und dunkel nach System, Deutsch; ohne Änderungswünsche abgenommen.
- **Auswirkungen auf Folge-Tasks (Tokens, Komponenten, Screens):** Task_12 baut das Theme aus `docs/design/tokens.json` (Test: Werte stammen aus den Tokens). Statusfarben als ThemeExtension. Neue Komponenten erst im Artefakt ergänzen.
