# Task_02: Kern-Screens entwerfen (Abnahme)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt, insbesondere den Abschnitt "Design-Abnahme".
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_02.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendetwas erstellt** wird.

**Typ: Design-Abnahme** – Dieser Task schreibt keinen Anwendungscode. Er ist erst fertig, wenn der Nutzer das Design ausdrücklich abgenommen hat.

## Ziel

Die drei wichtigsten Screens der App sind auf Basis des abgenommenen Design-Systems entworfen und vom Nutzer abgenommen, bevor App-Code entsteht.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_01 archiviert (Design-System abgenommen).
- **Vorgaben aus dem Interview:** Kern-Screens laut Nutzer: (1) Aufnahmeliste + Sync, (2) Aufnahme-Detail, (3) Pairing/Einrichtung. Anmutung ruhig & werkzeughaft, hell/dunkel. Der Screen „Gerät & Energie“ ist bewusst nicht dabei (Task_15).

## Umfang

**Gehört dazu:**

- **Aufnahmeliste + Sync:** Liste aller Aufnahmen (Datum/Uhrzeit, Dauer, Status: auf dem Gerät / synchronisiert / transkribiert / hochgeladen, Zeit „geschätzt“-Markierung), Verbindungszustand des Geräts, Sync-Aktion mit Fortschritt, Speicherfüllstand des Geräts kompakt, Leerzustand, Fehlerzustand (Gerät nicht erreichbar).
- **Aufnahme-Detail:** Player (Play/Pause, Position, Dauer), Transkript (oder „wird transkribiert“ / „kein Transkript“), Metadaten, Aktionen: teilen, erneut hochladen, löschen (mit Bestätigung).
- **Pairing/Einrichtung:** Erststart-Ablauf: Erklärung der Pairing-Geste am Gerät, Suche, Kopplung, Erfolg/Fehler; Eingabe/Prüfung des R2-Zugangs (Platzhalter-Felder, genaue Felder klärt Task_18).
- Jeweils hell und dunkel.

**Gehört nicht dazu:**

- Anwendungscode jeder Art, auch keine Theme- oder Token-Datei im Code (das übernimmt der erste Code-Task).

- Screen „Gerät & Energie“ (Task_15).

## Umsetzungsschritte

1. Das Design als Claude-Design-Artefakt anlegen: Artifact-Tool mit `action: "quickstart"` aufrufen (für Screens `intent: "design"`, mit dem abgenommenen Design-System aus Task_01 als Grundlage) und den dort genannten Typ verwenden. Ohne Artifact-Tool eine eigenständige HTML-Datei unter `docs/design/` anlegen.
- Pro Screen die Zustände zeigen, die in „Gehört dazu“ genannt sind (normal, leer, Fortschritt, Fehler).
- Nur Komponenten aus dem abgenommenen Design-System verwenden; fehlt etwas, zuerst das Design-System-Artefakt erweitern und abnehmen lassen.
- Dem Nutzer den Link nennen, die wichtigsten Entscheidungen kurz erklären und ausdrücklich um Abnahme oder Änderungswünsche bitten.
- Änderungswünsche am selben Artefakt umsetzen und erneut vorlegen, bis der Nutzer ausdrücklich zustimmt.
- Abnahme unten im Abschnitt "Abnahme" dokumentieren, Link und Stand in `Roadmap/README.md` unter "Design-Referenz" eintragen, die abgenommenen Werte in `docs/design.md` festhalten.

## Abnahme

Ersetzt bei diesem Task die automatisierten Tests. Erst ausfüllen, wenn der Nutzer ausdrücklich zugestimmt hat; der Agent erklärt das Design nie selbst für abgenommen.

<!-- ABNAHME-OFFEN: Nach der ausdrücklichen Zustimmung des Nutzers ausfüllen und diese Zeile löschen. -->

- **Abgenommen am:**
- **Artefakt (Link/Pfad, Stand):**
- **Zustimmung des Nutzers (wörtlich):**
- **Änderungen gegenüber dem ersten Entwurf:**

## Akzeptanzkriterien

- Alle drei Screens mit ihren Zuständen liegen in Hell und Dunkel vor.
- `docs/design.md` enthält die Screen-Liste mit kurzer Beschreibung der Zustände und den verwendeten Komponenten.
- Der Nutzer hat das Design ausdrücklich abgenommen; der Abschnitt "Abnahme" ist vollständig ausgefüllt.
- `Roadmap/README.md` (Abschnitt "Design-Referenz") und `docs/design.md` enthalten den abgenommenen Stand.

## Offene Fragen / Annahmen

- Genaue Felder für den R2-Zugang sind noch offen (Task_18 entscheidet zwischen API-Token und Worker mit signierten URLs). Im Entwurf als generisches Formular darstellen.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

- 2026-12-03: Erster Entwurf als Design-Canvas veröffentlicht: https://claude.ai/artifact/1jfWL8Mv6CoXr4M2FHHEpf (Version 3). 9 Screens à 390 × 844 hell, dieselben 9 in einer Reihe dunkel: Aufnahmeliste (Sync läuft, leer, Gerät nicht erreichbar), Detail (mit Transkript; wird transkribiert + Lösch-Dialog), Einrichtung (Pairing-Geste Dreifachklick, Suche/Kopplung, Erfolg + R2-Platzhalterfelder, Kopplung fehlgeschlagen). Alle Farben, Abstände, Radien und Komponenten aus dem Design-System-Entwurf (Task_01, https://claude.ai/artifact/FZRB2zEAxE3FTC3CgxK2z6); neue Muster nur als Zusammensetzung (Banner = error-container, Speicherzeile = Geräte-Pille-Meter, Schritt-Punkte).
- Inhalte aus der Firmware übernommen: Pairing nur nach Dreifachklick (120 s), Gerät nach Kurzklick 60 s sichtbar, Zeit „geschätzt“, Opus 16 kbps.
- **Abnahme offen** (Nutzer abwesend). Setzt die Abnahme von Task_01 voraus; Änderungen am Design-System wirken sich hier aus. Datei zurück in `Task_02.md` umbenannt.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitte "Design-Abnahme" und "Abschluss- und Archivierungs-Workflow".

- [ ] Design vom Nutzer ausdrücklich abgenommen, Abschnitt "Abnahme" ausgefüllt
- [ ] `Roadmap/README.md` (Design-Referenz) und `docs/design.md` aktualisiert
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks geprüft: UI-Tasks verweisen auf das abgenommene Design
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

<!-- ERKENNTNISSE-OFFEN: Vor der Archivierung ausfüllen und diese Zeile löschen. -->

Vor der Archivierung vom Agenten auszufüllen. Schreibe so, dass ein Agent, der diesen Task nie gesehen hat, davon bei späteren Tasks profitiert:

- **Umgesetzt (und Abweichungen vom Plan):**
- **Wichtige Design-Entscheidungen und ihre Gründe:**
- **Was der Nutzer ausdrücklich wollte oder abgelehnt hat:**
- **Auswirkungen auf Folge-Tasks (Tokens, Komponenten, Screens):**
