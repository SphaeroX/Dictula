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

- **Protokoll:** Zwei neue Befehle aus dem abgenommenen Entwurf: `BATTERY_FULL` 0x0A (Akkuschätzung 100 %, `bm_set_full` im Kern) und `UNPAIR` 0x0B (Bonds löschen, verzögert aus der Hauptschleife). Spezifikation, Vektoren (4 Fälle) und Tests in C, Python und Dart; CLI `dictula battery-full`, `dictula unpair`. `FW_BUILD` 12.
- **App:** `DeviceSettings` (Laden, Grenzen, Übertragen, Fehler mit „Erneut versuchen“, Offline-Cache, Akku voll, Kopplung löschen) und Screen nach Entwurf, erreichbar über Einstellungen → „Gerät & Energie“. Neue Abhängigkeit für Task_19: `file_picker` (MIT).
- **Tests (2026-12-03):** ctest 13 Suiten grün (neu: `bm_set_full`, Wartungs-Dispatch gegen Vektoren); pytest 117; Dart 191 (neu: Einstellungslogik 7, Screen 4, App-Weg 1). Screenshot-Abgleich hell/dunkel (`geraet_energie_*`) entspricht dem Entwurf (Schieber ohne Teilstriche nachgezogen).
- **Gerät:** Alle fünf CONFIG-Werte gesetzt (1500, DEEP_IMU, 2, 0, 120), Neustart, alle Werte unverändert gelesen, STATUS zeigt DEEP_IMU; danach Standardwerte zurück. `battery-full` über USB → 100 %. `unpair` über BLE → PC hat danach keinen Zugriff mehr.
- **Befund Windows:** Danach koppelte der Entwicklungs-PC nicht mehr neu (Windows bricht ab, bevor eine Pairing-Anfrage beim Gerät ankommt; NimBLE-Debuglog belegt). Gegenprobe mit der Firmware aus Task_11 (Commit 7ddfb6c): gleicher Fehler → Ursache im Windows-Bluetooth-Stack, nicht in der Firmware. Abhilfe durch den Nutzer: Bluetooth am PC aus/an oder Neustart.
- **Offen (Nutzer, Handy):** Einstellungen am Handy ändern; Moduswechsel LIGHT_BUTTON ↔ DEEP_IMU im Alltag.

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [x] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Bedienung am Handy durch Nutzer offen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Screen „Gerät & Energie“ mit allen Zuständen, CONFIG in Dart (schon seit Task_12 gegen Vektoren), Grenzen, Offline-Anzeige, Akku voll und Kopplung löschen inkl. zwei neuer Protokollbefehle.
- **Learnings & Stolpersteine:** `FakeDevice.reconnect()` muss den NVS-Zustand (CONFIG) übernehmen; in einer Dart-Kaskade bezieht sich `config` auf das neue Objekt → vorher lokal sichern. Lange Zahlenwerte in Zeilen mit `Expanded` + `TextAlign.end` absichern (Ahem-Schrift im Test ist breiter). `ble_store_clear` nicht im GATT-Callback, sondern verzögert aus der Hauptschleife.
- **Wichtige Entscheidungen und ihre Gründe:** Werte werden sofort übertragen (kein Speichern-Knopf, wie im Entwurf); bei Fehler bleibt der alte Wert sichtbar. Kopplung löschen vergisst lokal auch dann, wenn das Gerät nicht erreichbar ist (neu koppeln braucht ohnehin den Dreifachklick).
- **Auswirkungen auf Folge-Tasks:** Task_19 hängt die Update-Zeile über `firmwareUpdate` in den Screen (erledigt).
- **Hinweise zu Tests und Befehlen:** `flutter test test/settings test/ui/device_settings_screen_test.dart`; `uv run dictula config --port COM5 get|set …`, `battery-full`, `unpair`.
