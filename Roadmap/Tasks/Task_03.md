# Task_03: Firmware-Durchstich: Bring-up

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_03.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Ein lauffähiges ESP-IDF-Projekt läuft auf der echten Platine, alle Peripherie ist einmal angesprochen, und die Host-Test-Infrastruktur für den portablen C-Kern steht. Danach ist klar, dass Toolchain, Board und Testaufbau zusammenpassen.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Keine (Firmware ist unabhängig von den Design-Tasks).
- **Relevantes Vorwissen:** `docs/architecture.md` (Pinout, Entscheidungen), `docs/hardware/` (Schaltplan). Umgebung und Befehle aus `docs/` bzw. Root-`AGENTS.md` (entsteht bei der Initialisierung).

## Umfang

**Gehört dazu:**

- ESP-IDF-Projekt unter `firmware/` mit Komponenten-Gerüst `dictula_core` (portabel, ohne IDF-Includes) und `dictula_hal`.
- Konsole/Log über USB-Serial-JTAG, Sekundärkonsole aus.
- LED rot (GPIO10) und grün (GPIO8) einzeln schaltbar (aktiv LOW).
- Button GPIO9 einlesen (interner Pull-up, aktiv LOW), Log bei Drücken/Loslassen.
- I2C: LSM6DSL WHO_AM_I lesen (Adresse 0x6A, erwarteter Wert laut Datenblatt).
- SPI2: W25Q128 JEDEC-ID lesen (CS=21, CLK=0, MOSI=20, MISO=1).
- Host-Test-Setup für `dictula_core` in `tests/firmware/` (Unity o. ä., Build per CMake auf dem PC) mit einem ersten echten Test.
- Bring-up-Checkliste in `docs/hardware/bring-up.md` mit den Ergebnissen.

**Gehört nicht dazu:**

- Audio, Flash-Dateiformat, Sleep, BLE (spätere Tasks).

## Umsetzungsschritte

1. ESP-IDF-Version festlegen (stabile Linie) und in `docs/` dokumentieren; Projekt unter `firmware/` anlegen, `sdkconfig.defaults` mit USB-Serial-JTAG-Konsole.
2. `dictula_hal`-Interfaces für GPIO/LED, Button, I2C und SPI-Flash definieren; ESP32-C3-Implementierung schreiben.
3. `dictula_core` als reine C-Bibliothek anlegen (z. B. kleines Hilfsmodul wie CRC32, das später gebraucht wird) und per Host-Test absichern.
4. Boot-Selbsttest in `main`: LEDs nacheinander, WHO_AM_I, JEDEC-ID, Ergebnis ins Log.
5. Am Board flashen und Ergebnisse in `docs/hardware/bring-up.md` festhalten (inkl. Hinweis, ob LED_R und LED_G unabhängig sind).
6. Befehle für Build, Flash, Monitor und Host-Tests in `docs/testing.md` bzw. `docs/` eintragen.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Host-Test für das erste `dictula_core`-Modul (z. B. CRC32 gegen bekannte Referenzwerte).
- Hardware-Ergebnisse (WHO_AM_I, JEDEC-ID, LEDs, Button) werden als Log-Ausgabe belegt und in `docs/hardware/bring-up.md` dokumentiert; automatisierbar ist das hier noch nicht.

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- `idf.py build` läuft fehlerfrei; Flash über USB funktioniert.
- Log zeigt korrekte LSM6DSL-WHO_AM_I und W25Q128-JEDEC-ID.
- Rote und grüne LED lassen sich unabhängig ein- und ausschalten; Button-Ereignisse erscheinen im Log.
- Host-Tests in `tests/firmware/` laufen mit einem dokumentierten Befehl grün.

## Offene Fragen / Annahmen

- Annahme: Die bestückte Platine flasht über USB-Serial-JTAG ohne manuelles BOOT-Halten. Falls nicht, Vorgehen dokumentieren.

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
