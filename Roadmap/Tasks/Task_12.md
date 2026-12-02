# Task_12: App-Durchstich: Design-Tokens und Pairing

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_12.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Die Flutter-App existiert, übernimmt das abgenommene Design zentral und kann das Gerät über den Pairing-/Einrichtungs-Screen koppeln und verbinden. Damit ist der App-Stack Ende zu Ende geprüft.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_02 und Task_11 archiviert.
- **Relevantes Vorwissen:** Abgenommenes Design: `Roadmap/README.md`, Abschnitt "Design-Referenz", und `docs/design.md`. Gestaltungswerte nur aus den zentralen Design-Tokens. Protokoll: `docs/protocol.md`, Testvektoren aus Task_08. Nur Android.

## Umfang

**Gehört dazu:**

- Flutter-Projekt unter `app/` (nur Android), Projektstruktur `lib/{ble,protocol,sync,storage,player,transcribe,export,ui}`.
- Design-Tokens aus `docs/design.md` als zentrales Theme (hell/dunkel, folgt System).
- Dart-Implementierung des Protokolls (Framing, Befehle `HELLO`, `SET_TIME`, `STATUS`).
- BLE-Schicht (z. B. flutter_blue_plus): Scannen, Bonding, Verbinden, Wiederverbinden; Berechtigungen (Android 12+ BLUETOOTH_SCAN/CONNECT).
- Pairing/Einrichtungs-Screen laut Entwurf (R2-Teil nur als Platzhalter ohne Funktion).
- Testpaket `tests/app/` (Dart-Package mit Pfad-Abhängigkeit auf `app/`).

**Gehört nicht dazu:**

- Sync und Liste (Task_13).
- R2-Zugang (Task_18).

## Umsetzungsschritte

1. Flutter-Projekt anlegen, Lint-Regeln aus `docs/` anwenden.
2. Theme aus den Tokens bauen; Test, dass Werte aus den Tokens kommen.
3. Protokoll in Dart gegen die gemeinsamen Testvektoren implementieren.
4. BLE-Schicht hinter einem Interface mit Fake-Transport für Tests.
5. Pairing-Screen implementieren.
6. Am Handy: Erstkopplung, App-Neustart, automatisches Wiederverbinden, `SET_TIME` bei Connect.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Dart-Tests Protokoll gegen gemeinsame Testvektoren.
- Unit-Test: Theme enthält die Token-Werte aus `docs/design.md` (hell/dunkel).
- Widget-Tests Pairing-Screen (Suche, Erfolg, Fehler) mit Fake-Transport.

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- App koppelt mit dem Gerät, verbindet nach Neustart automatisch und setzt die Zeit (Gerät zeigt Zeit über `dictula status`).
- Pairing-Screen stimmt mit dem abgenommenen Entwurf überein (Screenshot-Abgleich hell/dunkel, im Task notiert).
- Alle Tests in `tests/app/` grün.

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
