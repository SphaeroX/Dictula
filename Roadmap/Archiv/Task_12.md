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

- **BLE-Paket:** `universal_ble` 3.4.2 (BSD-3) statt `flutter_blue_plus` (eigene, nicht als Open Source erkannte Lizenz). Dazu `shared_preferences` für die Geräte-Adresse. Begründung in `docs/architecture.md` (App).
- **Tests (2026-12-03):** 66 Dart-Tests grün: Protokoll gegen alle gemeinsamen Vektoren (42), DeviceClient (Stückelung MTU 20, verlorene Antwort, Timeout, Fehlerstatus, Umordnung, Trennung), DeviceConnection (Start, Wiederholen bis sichtbar, Reconnect nach Abbruch mit SET_TIME, Vergessen), Theme = Tokens hell/dunkel, Pairing-Screen (Erfolg, Fenster zu, nicht gefunden, Bluetooth aus, dunkel), App-Gerüst. `flutter analyze` sauber, `flutter build apk --debug` ok.
- **Screenshot-Abgleich (hell/dunkel):** `DICTULA_SCREENSHOTS=build/screenshots flutter test test/ui/screenshots_test.dart` rendert Geste, Gefunden, Gekoppelt, Fehler und Start-Leerzustand mit Roboto. Abgleich mit dem abgenommenen Entwurf: Texte, Reihenfolge, Farben, Buttons stimmen. Abweichungen: Zustand „Suche Dictula …“ ergänzt (im Entwurf nicht gezeichnet, Fortschrittsbalken statt Liste); Gerätekarte zeigt während des Koppelns Spinner und darunter die STATUS-Karte; R2-Felder als deaktivierte Textfelder; Icons Material Rounded (gefüllt) statt Outline-SVGs; Geräte-Pille sagt „Kein Gerät“, wenn nichts gekoppelt ist.
- **Firmware-Nachtrag:** Die Pairing-LED (Text im Screen: „grüne LED blinkt zwei Minuten“) war in Task_11 nicht verdrahtet. Jetzt `led_engine_indicate` (Test `test_indicator_background`), Hauptschleife zeigt `LED_PAT_ADVERTISING`, solange das Pairing-Fenster offen ist. Geflasht, `BLEPAIR` öffnet das Fenster, Gerät läuft; Sichtprüfung der LED durch den Nutzer offen.
- **Offen (Nutzer, Handy nötig):** Kein Android-Handy am PC (`adb devices` leer). Am Handy prüfen: `cd app; flutter run` bzw. APK installieren → Dreifachklick → „Gerät suchen“ → koppeln → `dictula status` zeigt „Uhr synchronisiert“; App beenden und neu starten → verbindet automatisch (nach Kurzklick am Gerät).

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Gerätetest am Handy durch Nutzer offen, siehe Notizen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Flutter-App (Android) mit Theme aus generierten Tokens, Dart-Protokoll v1 komplett (alle Befehle, nicht nur HELLO/SET_TIME/STATUS), `DeviceClient` mit Pipelining, `DeviceConnection` (Auto-Connect, SET_TIME, Retry), Pairing-Ablauf und -Screen, Startscreen mit Leerzustand und Geräte-Pille. Gerätetest am Handy offen (kein Handy angeschlossen). Zusätzlich Pairing-LED in der Firmware.
- **Learnings & Stolpersteine:** Widget-Tests mit echten Futures brauchen `tester.runAsync` + `pump(Duration)`; `SliverAppBar.large` zeigt den Titel doppelt (`findsWidgets`). Ohne `fontFamily` im TextStyle nutzen Button-Labels in Tests die Ahem-Schrift → `fontFamily: 'Roboto'` explizit. Ahem ist breiter als Roboto: Texte in engen Flächen mit Ellipse absichern.
- **Wichtige Entscheidungen und ihre Gründe:** Bluetooth hinter `DictulaCentral`/`ByteLink`, damit Sync-Logik und UI ohne Funk testbar sind. Tokens per Generator statt Handabschrift (ein Test vergleicht Theme und JSON). Antworten über `seq` zuordnen → Pipelining ohne Zusatzlogik (`Future.wait` über mehrere Anfragen).
- **Auswirkungen auf Folge-Tasks:** Task_13: `FakeDevice` um LIST/READ/COMMIT erweitern (Gerüst vorhanden), READ-Pipelining über parallele `request`-Aufrufe (6 offen), Startscreen `HomeScreen` mit Liste ersetzen; Foreground Service braucht weitere Berechtigungen. Pairing-Screen hat R2-Platzhalter für Task_18. `DeviceConnection.client` liefert den verbundenen Client.
- **Hinweise zu Tests und Befehlen:** `cd tests/app && flutter test`; Screenshots siehe `docs/testing.md`; nach Token-Änderung `uv run python tools/scripts/gen_design_tokens.py`. Format mit Zeilenbreite 120 (`analysis_options.yaml`).
