# Task_10: Deep Sleep mit IMU-Wake (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_10.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Zusätzlich zum Light Sleep gibt es den Modus DEEP_IMU: Das Gerät geht nach Ruhe in Deep Sleep und wird über Bewegung/Tap (LSM6DSL INT1 an GPIO5) geweckt, danach ist der Button bereit. Der Modus ist per `CONFIG_SET` wählbar und überlebt Resets.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_09 archiviert.
- **Relevantes Vorwissen:** `docs/architecture.md`, Abschnitt Sleep. GPIO9 kann beim C3 nicht aus Deep Sleep wecken; GPIO0–5 schon. Deep-Sleep-Wake ist ein Reboot.

## Umfang

**Gehört dazu:**

- LSM6DSL: Accelerometer Low-Power (12,5–26 Hz), Wake-up-Interrupt und optional Tap auf INT1, einstellbare Schwelle (drei Stufen).
- Deep Sleep mit GPIO5-Wake, Wachfenster im Light Sleep nach Wake (Default 60 s, 15 s – 10 min), jede Bewegung verlängert.
- Zustand über Reboot: Ring-Index, `boot_id`, Zeitbasis, Akkumodell im RTC-Memory.
- GPIO-Hold für Flash-CS und LEDs, Mics in Ruhe; schneller Boot (Logs aus, Validierung beim Wake überspringen).
- Auswertung des Wake-Grunds, Latch quittieren, Button zuerst pollen.
- Fallback auf LIGHT_BUTTON, wenn IMU nicht antwortet oder INT1 dauerhaft aktiv ist; Meldung in `STATUS`.
- Sicherheits-Timer-Wake alle 24 h.
- NVS-Einstellungen `sleep_mode`, `imu_wake_threshold`, `imu_wake_source`, `awake_window_s`, `hold_ms` über `CONFIG_GET/SET` (USB).

**Gehört nicht dazu:**

- App-Oberfläche für diese Einstellungen (Task_16).

## Research vorab

Vom Nutzer für diesen Task gewählt. Vor dem ersten Code (aber nach der `RUN_`-Umbenennung) wird die Theorie aufgearbeitet. Erst wenn die Aufarbeitung steht, beginnen die Umsetzungsschritte.

- **Zu klärende Fragen:** Wie konfiguriert man beim LSM6DSL Wake-up- und Tap-Erkennung im Low-Power-Modus richtig (Register, Schwellen, Dauer, Latching, Stromaufnahme)? Welche Schwellen unterscheiden „Gerät wird hochgenommen / Button gedrückt“ von „liegt im Rucksack im Bus“? Was muss beim ESP32-C3 für Deep Sleep beachtet werden (RTC-Memory-Größe, GPIO-Hold, Boot-Zeit nach Wake, Pegel an Strapping-Pins)? Wie lange dauert der Wake bis zur Aufnahmebereitschaft?
- **Vorgegebene Quellen / Normen / Referenzwerte:** keine vorgegeben; Ausgangspunkt sind die Quellen in `docs/architecture.md`.
- **Freigabe durch den Nutzer vor der Umsetzung:** nein – nur informieren, wenn das Ergebnis vom Plan dieses Tasks abweicht

Vorgehen:

1. Recherchieren (Websuche, Fachliteratur, Dokumentation, Papers). Quellen mit Link notieren; keine Formel ohne Quelle oder eigene Herleitung übernehmen.
2. Die Theorie in `docs/research/Task_10-<thema>.md` aufarbeiten: Modell und Formeln mit Einheiten, betrachtete Varianten mit Vor- und Nachteilen, gewählter Ansatz mit Begründung, Gültigkeitsgrenzen und Annahmen, numerische Fallstricke.
3. **Testorakel ableiten:** Referenzwerte, analytische Lösungen, Grenzfälle oder Erhaltungsgrößen festhalten, gegen die die Tests in `tests/` prüfen. Die Tests prüfen gegen diese Werte, nicht gegen die eigene Implementierung.
4. Weicht das Ergebnis vom Plan dieses Tasks ab, Umsetzungsschritte und Akzeptanzkriterien anpassen und den Nutzer informieren, bevor Code entsteht. Ist oben eine Freigabe verlangt, die Aufarbeitung dem Nutzer vorlegen und erst nach seiner ausdrücklichen Zustimmung mit der Umsetzung beginnen.
5. Link auf die Aufarbeitung hier eintragen: **Aufarbeitung:** `docs/research/Task_10-deep-sleep-imu.md`

## Umsetzungsschritte

1. IMU-Treiber für Low-Power-Wake und Tap implementieren.
2. Power-State-Machine im Kern für beide Modi tabellengetrieben erweitern.
3. RTC-Memory-Zustand und Wiederherstellung implementieren; Voll-Scan nur bei Kaltstart.
4. GPIO-Hold und Schnellstart konfigurieren.
5. Konfiguration in NVS + Protokoll (`CONFIG_GET/SET`) und CLI (`dictula config`).
6. Praxistest: Tisch, Hosentasche, Gehen, Tap; Fehl-Wake-Rate und Wake-Latenz protokollieren.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Host-Tabellentests der Power-State-Machine für beide Modi (Wachfenster, Verlängerung, Fallback, 24-h-Timer).
- Host-Tests Serialisierung/Wiederherstellung des RTC-Zustands (inkl. ungültiger Daten → Voll-Scan).
- Host-/pytest-Tests für `CONFIG_GET/SET` gegen Testvektoren.

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Moduswechsel per `dictula config set sleep_mode=DEEP_IMU` wirkt beim nächsten Einschlafen und bleibt nach Reset erhalten.
- Im DEEP_IMU-Modus: Gerät hochnehmen → innerhalb der gemessenen Latenz aufnahmebereit; Aufnahme funktioniert; keine Daten im Ring gehen über Deep-Sleep-Zyklen verloren.
- Fallback greift bei abgeklemmter/stummer IMU (simuliert) und ist in `STATUS` sichtbar.
- Alle Tests grün.

## Offene Fragen / Annahmen

- Kein µA-Messgerät (siehe Task_09); Stromziel ~96 µA bleibt ggf. gerechnet.
- Default-Schwelle muss sich im Alltag bewähren; nach dem Praxistest mit dem Nutzer abstimmen.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

- **Abweichungen vom Plan (Research):** (1) Tap-Wake nicht umgesetzt – braucht laut AN5040 ≥ 416 Hz (~150 µA); `imu_wake_source` ist reserviert (nur 0 = Bewegung). (2) Ring-Index nicht im RTC-Speicher (48 KB > 8 KB); Mount läuft beim Wake neu (≈ 214 ms). (3) ESP-IDF v6: `esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown()` statt der alten Deep-Sleep-GPIO-API.
- Protokoll: CONFIG-Schlüssel 2–5 und STATUS `flags`/`sleep_mode` in `docs/protocol.md`, Vektoren in `tests/vectors/protocol` (C + Python geprüft, Dart in Task_12).
- Host: `test_power_fsm` (12 Tests: Konfig-Vektoren, Wachfenster, Fallback, Timer-Wake, RTC-Zustand) grün.
- Gerät (2026-12-03): `IMUTEST 0` OK (Ereignis → INT1 HIGH, WAKE_UP_SRC 0x0A, quittiert → LOW). Der IMU-Selbsttest löst den Slope-Filter nicht aus (Kraft baut sich zu langsam auf); als Auslöser dient der erste Sample-Sprung nach dem Einschalten. `DEEPTEST imu`: Deep-Sleep-Wake über GPIO5 (cause=imu). `DEEPTEST 5` 3×: Timer-Wake, `boot_id` gleich, Wake-to-Ready 411–412 ms. Config `sleep_mode=DEEP_IMU` überlebt Reset; mit USB kein Deep Sleep; `IMUFAIL` → STATUS zeigt Fallback; ungültiger Wert → BAD_ARG. Modus am Ende wieder LIGHT_BUTTON.
- **Offen (Nutzer):** Praxistest ohne USB: `dictula config --port COM5 set sleep_mode=DEEP_IMU`, Gerät abstecken, 60 s liegen lassen (Deep Sleep), hochnehmen → nach ~0,4 s Button bereit, Aufnahme machen; Tisch/Hosentasche/Gehen: Fehl-Wakes beobachten und Schwelle (`imu_wake_threshold` 0/1/2) abstimmen. Strom ~96 µA bleibt gerechnet.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** `dictula_core/{dconfig,power_fsm,rtc_state}`, IMU-Wake-Treiber in `dictula_hal/hal_imu`, Deep Sleep in `main/power.c` (Wachfenster, Latch, CS-Hold, Timer 24 h, Fallback), `boot_id`/Gerätezeit über Deep Sleep, Akkukonto mit `BM_STATE_DEEP` (96 µA), CLI `dictula config`, Testbefehle `IMUTEST`, `DEEPTEST <s>|imu`, `WAKEINFO`, `IMUFAIL`. Abweichungen: kein Tap, kein Index im RTC-Speicher (siehe Notizen). Praxistest mit Bewegung steht aus.
- **Learnings & Stolpersteine:** Der LSM6DSL-Latch fällt erst mit dem nächsten ODR-Sample (80 ms bei 12,5 Hz) – sofort nach dem Quittieren gelesen wirkt INT1 „hängend“. WAKE_DUR ≥ 1 verlangt ein länger anhaltendes Ereignis; ein einzelner Sprung reicht nur in Stufe 0. Deep Sleep trennt USB; Tests darum immer mit Timer-Wake und Ergebnisabfrage danach (`WAKEINFO`). `RTC_NOINIT_ATTR` funktioniert in v6.1.1.
- **Wichtige Entscheidungen und ihre Gründe:** Gerätezeit = RTC-Zeit statt `esp_timer`, damit `(boot_id, rtc_ms)` über Deep Sleep eindeutig bleibt. Fallback bleibt bis zum Kaltstart (keine Pendelei). Empfindlichkeitsstufen 2/5/10 × 31,25 mg mit WAKE_DUR 0/1/2 als Startwerte.
- **Auswirkungen auf Folge-Tasks:** Task_11: BLE-Verbindung muss als Aktivität zählen (`pfsm_inputs_t` um `syncing` erweitern oder `button_active`/eigenes Flag setzen), sonst geht das Gerät mitten im Sync in Deep Sleep; nach Deep-Sleep-Wake muss BLE neu starten. Task_15/16: Einstellungen = CONFIG-Schlüssel 1–5 (Bereiche in `docs/protocol.md`), Fallback-Flag in STATUS anzeigen. Wake-to-Ready (412 ms) ließe sich mit asynchronem Mount weiter senken.
- **Hinweise zu Tests und Befehlen:** `ctest -R power_fsm`; Gerät: siehe `docs/testing.md` (IMUTEST, DEEPTEST, WAKEINFO, config).
