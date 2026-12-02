# Task_09: Light Sleep (LIGHT_BUTTON) und Akkumodell

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_09.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Das Gerät schläft im Standby im Light Sleep und wacht per Button sofort auf, ohne dass eine Aufnahme verloren geht. Der Akkustand wird per Software geschätzt und ist über `STATUS` abrufbar.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_08 archiviert.
- **Relevantes Vorwissen:** `docs/architecture.md`, Abschnitte Sleep und Kennzahlen (Ziel ~215 µA, ~33 Tage bei 200 mAh). PM-Lock während Aufnahme (I2S braucht PLL); kein Sleep, solange ein USB-Host verbunden ist.

## Umfang

**Gehört dazu:**

- `esp_pm` mit automatischem Light Sleep, GPIO9-Wake (Level, aktiv LOW).
- Flash in Deep-Power-Down, IMU Power-down, Mics ohne Takt im Standby.
- PM-Locks für Aufnahme, Sync und USB-Verbindung.
- LED-Muster mit niedrigem Duty-Cycle prüfen.
- `dictula_core/battery_model`: Zustandszeiten × kalibrierte Ströme, Reset auf 100 % nach erkanntem längeren USB-Host-Kontakt, Brownout-Warnung; Ausgabe in `STATUS`.
- RTC-Watchdog aktiv, Brownout-Verhalten konfiguriert.

**Gehört nicht dazu:**

- Deep Sleep / IMU-Wake (Task_10).
- BLE-Advertising (Task_11).

## Umsetzungsschritte

1. Power-Management konfigurieren und Wake-Quelle einrichten.
2. Peripherie-Abschaltung in der HAL implementieren.
3. Wake-to-Record-Latenz messen (Druck bis erstes Sample im Puffer), Pre-Roll prüfen.
4. Akkumodell im Kern testgetrieben implementieren, Stromwerte aus `docs/architecture.md` als Startwerte.
5. Ruhestrom so gut wie möglich bestimmen (siehe offene Frage) und dokumentieren.
6. 24-h-Dauertest im Standby mit Aufnahmen zwischendurch.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Host-Tests `battery_model`: Verbrauch pro Zustand, Reset-Regeln, Untergrenzen, Brownout-Flag.
- Host-Test: FSM/Power-Zustände verhindern Sleep während Aufnahme/Sync (Lock-Logik im Kern).

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Im Standby schläft das Gerät (Log/Zähler belegen Sleep-Anteil), Button weckt zuverlässig (50 von 50 Versuchen).
- Wake-to-Record-Latenz gemessen und notiert; erstes gesprochenes Wort ist in der Aufnahme.
- `dictula status` zeigt geschätzten Akkustand.
- Host-Tests grün.

## Offene Fragen / Annahmen

- Kein µA-Messgerät vorhanden: Ruhestrom kann nur indirekt (z. B. Akkuspannungsverlauf über Tage mit Multimeter, falls vorhanden) bestimmt werden. Mit dem Nutzer klären, ob ein Messgerät (z. B. Nordic PPK2) beschafft wird; ohne Messung gilt das Strom-Kriterium als „gerechnet, nicht gemessen“.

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
