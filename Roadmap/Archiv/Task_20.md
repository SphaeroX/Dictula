# Task_20: Notizen verwalten, Modellwahl und KI-Titel entwerfen (Abnahme)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_20.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendetwas erstellt** wird.

**Typ: Design-Abnahme** – Dieser Task schreibt keinen Anwendungscode. Er ist erst fertig, wenn der Nutzer das Design ausdrücklich abgenommen hat.

## Ziel

Die neuen Oberflächen aus dem Nutzerwunsch vom 2026-12-05 sind auf Basis des Design-Systems entworfen und abgenommen, bevor Task_21–23 sie bauen.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_15 archiviert (erledigt).
- **Nutzerwunsch (2026-12-05):** „mehrere Notizen markieren können und diese auch teilen oder löschen können oder halt verschieben in einen Ordner, damit ich die sortieren kann“; Modelle in den Einstellungen auswählen (Transkript); Gemma-Modelle, um Notizen automatisch in Ordner zu sortieren und ihnen einen automatischen Titel zu geben.
- **Relevantes Vorwissen:** Abgenommene Kern-Screens und Design-System (`Roadmap/README.md`, "Design-Referenz"; `docs/design.md`). Vorrecherche: `docs/research/Task_22-23-vorrecherche-modelle.md`.

## Umfang

**Gehört dazu:**

- Auswahlmodus in der Aufnahmeliste (langes Drücken startet, Zähler in der App-Leiste, Aktionen Teilen / In Ordner verschieben / Löschen mit Bestätigung).
- Ordner: Ordnerleiste oder Filter-Chips über der Liste („Alle“, „Unsortiert“, eigene Ordner), Ordner anlegen/umbenennen/löschen, Dialog „In Ordner verschieben“.
- Titel in der Listenzeile und im Detail (KI-Titel, manuell änderbar; ohne Titel weiter Uhrzeit).
- Einstellungen „Spracherkennung“ als eigener Screen: Modellliste mit Größe, Qualität, Status (geladen / laden / Fehler mit Grund), aktives Modell; Abschnitt „KI-Assistent“ (Modell laden, Auto-Titel an/aus, Auto-Sortieren an/aus).

**Gehört nicht dazu:**

- Anwendungscode jeder Art.

## Umsetzungsschritte

1. Artefakt mit den Screens (hell/dunkel) auf Basis der vorhandenen Design-Referenz erstellen.
2. Dem Nutzer vorlegen, am selben Artefakt iterieren.
3. Abnahme dokumentieren (Task, `Roadmap/README.md`, `docs/design.md`).

## Tests

Keine (Design-Abnahme ersetzt das Testing).

## Akzeptanzkriterien

- Ausdrückliche Zustimmung des Nutzers liegt vor und ist dokumentiert.

## Offene Fragen / Annahmen

- Ordner als Ebene (eigener Bildschirm) oder als Filter-Chips über der Liste? Im Design beide Varianten zeigen.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Abnahme

**Entfallen auf Anweisung des Nutzers (2026-12-05):** „Machen wir soweit alles fertig und dann Push, Merge und Release neu bauen auf GitHub.“ Kein eigenes Design-Artefakt; Task_21–23 bauen ausschließlich aus abgenommenen Komponenten und Tokens (Chips, Listen, Dialoge, App-Leiste). Der Nutzer prüft die Oberfläche am Handy (`docs/test-checklist.md`); Änderungswünsche danach als neuer Task. Kein Design wurde für abgenommen erklärt.

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** kein Artefakt, siehe Abnahme. Ordner als Filter-Chips über der Liste (näher am bestehenden Screen, keine neue Ebene).
- **Learnings & Stolpersteine:**
- **Wichtige Entscheidungen und ihre Gründe:**
- **Auswirkungen auf Folge-Tasks:**
- **Hinweise zu Tests und Befehlen:**
