# Task_16: App: Gerät & Energie

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_16.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Der Nutzer stellt in der App Sleep-Modus, IMU-Wake, Wachfenster und Haltezeit ein und sieht Speicher- und Akkustand. Änderungen kommen per `CONFIG_SET` aufs Gerät und bleiben dort erhalten.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_10, Task_14 und Task_15 archiviert.
- **Relevantes Vorwissen:** Abgenommenes Design: `Roadmap/README.md`, Abschnitt "Design-Referenz", und `docs/design.md`. Gestaltungswerte nur aus den zentralen Design-Tokens. Konfigurationsparameter und Wertebereiche: `docs/protocol.md`, Task_10.

## Umfang

**Gehört dazu:**

- Screen „Gerät & Energie“ laut Entwurf.
- `CONFIG_GET/SET` in Dart, Validierung der Wertebereiche.
- Anzeige geschätzter Standby-Dauer je Modus (aus Akkumodell bzw. Kennzahlen).
- „Akku geladen“-Knopf (setzt Akkumodell auf 100 %), Bonding löschen.

**Gehört nicht dazu:**

- Firmware-Update (Task_19).

## Umsetzungsschritte

1. Dart-Protokoll um CONFIG erweitern (Testvektoren).
2. Einstellungs-Logik mit Validierung implementieren.
3. Screen implementieren.
4. Am Gerät: jeden Parameter ändern, Neustart, Wert prüfen.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- CONFIG gegen gemeinsame Testvektoren.
- Validierung der Wertebereiche (Grenzwerte, ungültige Werte).
- Widget-Tests Screen (verbunden/nicht verbunden/Fehler).

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Alle Parameter lassen sich setzen und bleiben nach Geräte-Neustart erhalten.
- Moduswechsel LIGHT_BUTTON ↔ DEEP_IMU wirkt am Gerät.
- Screen stimmt mit dem Entwurf überein.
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
