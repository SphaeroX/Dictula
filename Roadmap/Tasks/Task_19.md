# Task_19: OTA A/B mit Rollback

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_19.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Neue Firmware lässt sich über das Sync-Protokoll per App (BLE) oder CLI (USB/BLE) einspielen. Ein abgebrochenes oder defektes Update führt automatisch zur alten Firmware zurück.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_11 und Task_16 archiviert.
- **Relevantes Vorwissen:** `docs/architecture.md`: interner Flash mit zwei OTA-Slots (~1,75 MB) + NVS. Protokoll-Befehle `OTA_BEGIN/DATA/END` sind seit Task_08 reserviert. Abgenommenes Design: `Roadmap/README.md`, Abschnitt "Design-Referenz", und `docs/design.md`. Gestaltungswerte nur aus den zentralen Design-Tokens.

## Umfang

**Gehört dazu:**

- Partitionstabelle mit zwei OTA-Slots (falls noch nicht geschehen) und App-Rollback (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`).
- Protokoll `OTA_BEGIN/DATA/END` mit Größe, SHA-256, fortsetzbar per Offset.
- Selbsttest nach Update (Peripherie, Ring-Recovery) → als gültig markieren, sonst Rollback.
- CLI `dictula ota <bin>` (USB und BLE).
- App: Firmware-Update im Screen „Gerät & Energie“ (Datei wählen, Fortschritt, Ergebnis).

**Gehört nicht dazu:**

- Automatische Update-Verteilung aus dem Internet.

## Umsetzungsschritte

1. Partitionierung und Bootloader-Optionen prüfen/setzen.
2. OTA-Befehle im Kern (Zustandslogik host-testbar) und HAL implementieren.
3. Selbsttest und Gültig-Markierung implementieren.
4. CLI-Befehl implementieren.
5. App-Funktion im bestehenden Screen ergänzen (im abgenommenen Design; fehlende Elemente vorher abnehmen lassen).
6. Tests am Gerät: erfolgreiches Update, Abbruch mittendrin, absichtlich defektes Image.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Host-Tests der OTA-Zustandslogik (falsche Reihenfolge, falsche Prüfsumme, Fortsetzen).
- pytest/Dart-Tests der OTA-Befehle gegen Testvektoren.
- Widget-Test Update-Ablauf in der App mit Fake-Transport.

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Update per CLI und per App funktioniert; Version in `STATUS` ändert sich.
- Abbruch mittendrin → Gerät startet weiter mit alter Firmware.
- Defektes Image (Selbsttest schlägt fehl) → automatischer Rollback (im Task protokolliert).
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
