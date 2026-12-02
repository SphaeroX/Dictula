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

<!-- RESEARCH-OFFEN: Nach Abschluss der Aufarbeitung Link eintragen und diese Zeile löschen. -->

- **Zu klärende Fragen:** Wie konfiguriert man beim LSM6DSL Wake-up- und Tap-Erkennung im Low-Power-Modus richtig (Register, Schwellen, Dauer, Latching, Stromaufnahme)? Welche Schwellen unterscheiden „Gerät wird hochgenommen / Button gedrückt“ von „liegt im Rucksack im Bus“? Was muss beim ESP32-C3 für Deep Sleep beachtet werden (RTC-Memory-Größe, GPIO-Hold, Boot-Zeit nach Wake, Pegel an Strapping-Pins)? Wie lange dauert der Wake bis zur Aufnahmebereitschaft?
- **Vorgegebene Quellen / Normen / Referenzwerte:** keine vorgegeben; Ausgangspunkt sind die Quellen in `docs/architecture.md`.
- **Freigabe durch den Nutzer vor der Umsetzung:** nein – nur informieren, wenn das Ergebnis vom Plan dieses Tasks abweicht

Vorgehen:

1. Recherchieren (Websuche, Fachliteratur, Dokumentation, Papers). Quellen mit Link notieren; keine Formel ohne Quelle oder eigene Herleitung übernehmen.
2. Die Theorie in `docs/research/Task_10-<thema>.md` aufarbeiten: Modell und Formeln mit Einheiten, betrachtete Varianten mit Vor- und Nachteilen, gewählter Ansatz mit Begründung, Gültigkeitsgrenzen und Annahmen, numerische Fallstricke.
3. **Testorakel ableiten:** Referenzwerte, analytische Lösungen, Grenzfälle oder Erhaltungsgrößen festhalten, gegen die die Tests in `tests/` prüfen. Die Tests prüfen gegen diese Werte, nicht gegen die eigene Implementierung.
4. Weicht das Ergebnis vom Plan dieses Tasks ab, Umsetzungsschritte und Akzeptanzkriterien anpassen und den Nutzer informieren, bevor Code entsteht. Ist oben eine Freigabe verlangt, die Aufarbeitung dem Nutzer vorlegen und erst nach seiner ausdrücklichen Zustimmung mit der Umsetzung beginnen.
5. Link auf die Aufarbeitung hier eintragen: **Aufarbeitung:** `docs/research/…`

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
