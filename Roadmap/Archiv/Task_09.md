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

- Host: `test_battery_model` (12 Tests inkl. Sleep-Regeln aus `power_policy`) grün.
- Gerät (2026-12-02): `AUTOSLEEP 30` → 29 998 ms von 30 000 ms im automatischen Light Sleep, 1 Aufwachen; `SLEEPTEST 20` (manueller Light Sleep) ebenfalls 100 %, danach Neustart und USB wieder da. Aufnahme mit PM-Locks: `REC 5` ohne Drops. Wake-to-Record 122 ms (Druck → erster Audioblock). `dictula status` zeigt „Akku 100 % (geschätzt)“.
- **Offen (Nutzer):** 50/50 Button-Wake ohne USB (Gerät vom PC trennen, 50× kurz drücken, jedes Mal muss das Status-Muster kommen; danach an USB `BATT` → `sleeps` und `auto_sleep` prüfen); „erstes gesprochenes Wort in der Aufnahme“ hörbar prüfen; 24-h-Standby-Test ohne USB. Ohne µA-Messgerät bleibt der Ruhestrom „gerechnet, nicht gemessen“ (PPK2 o. ä. würde die Tabelle `BM_CURRENT_UA` kalibrieren).

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** `dictula_core/battery_model`, `dictula_core/power_policy`, `main/power.c` (esp_pm, GPIO-Wake, Locks, Akkukonto, Testbefehle `SLEEPTEST`, `AUTOSLEEP`, `SLEEPSTAT`, `BATT`), Flash Deep-Power-Down, IMU Power-down, Writer schläft bei vollem Pool, `STATUS` mit Akku. 50/50-Button-Test und 24-h-Test stehen aus (Nutzer abwesend, USB muss dafür getrennt sein).
- **Learnings & Stolpersteine:** USB-Serial-JTAG fällt im Light Sleep aus und kommt danach nicht zuverlässig zurück → Sleep nur ohne USB; Tests mit USB enden immer mit `esp_restart()`. Ergebnisse über den Neustart in `RTC_NOINIT_ATTR`-Variablen retten. `gpio_wakeup_enable` macht den Pin-Interrupt zum Level-Interrupt → im ISR sperren und erst nach dem Loslassen wieder freigeben. `CONFIG_PM_LIGHT_SLEEP_CALLBACKS` liefert die tatsächliche Schlafzeit für das Akkukonto.
- **Wichtige Entscheidungen und ihre Gründe:** Sleep-Entscheidung im Kern (testbar), Durchsetzung über einen `NO_LIGHT_SLEEP`-Lock der Hauptschleife. Akku nur geschätzt (kein Messpfad); Reset auf 100 % nach 90 min USB am Stück.
- **Auswirkungen auf Folge-Tasks:** Task_10: Deep Sleep mit IMU-Wake ergänzt `power.c`; ein CONFIG-Schlüssel `sleep_mode` muss in `docs/protocol.md` + Vektoren ergänzt werden. Task_11: BLE-Sync muss `syncing` in `power_inputs_t` setzen; Advertising-Schleifenmuster verhindert derzeit Schlaf (`led_busy`) → für BLE die LED zeitgesteuert ohne Hauptschleifen-Polling lösen oder Muster nur kurz zeigen. Kalibrierte Ströme gehören in `BM_CURRENT_UA`.
- **Hinweise zu Tests und Befehlen:** `ctest -R battery_model`; Gerät: `BATT`, `AUTOSLEEP 30` + 35 s warten + `SLEEPSTAT` (siehe `docs/testing.md`).
