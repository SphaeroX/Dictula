# Task_14: App: Aufnahme-Detail und Player

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_14.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Jede Aufnahme lässt sich im Detail öffnen, abspielen, teilen und löschen. Löschen entfernt die Aufnahme auf dem Handy und – falls noch vorhanden – auf dem Gerät.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_13 archiviert.
- **Relevantes Vorwissen:** Abgenommenes Design: `Roadmap/README.md`, Abschnitt "Design-Referenz", und `docs/design.md`. Gestaltungswerte nur aus den zentralen Design-Tokens.

## Umfang

**Gehört dazu:**

- Detail-Screen laut Entwurf: Player (Play/Pause, Seek, Dauer), Metadaten, Platzhalter für Transkript.
- Wiedergabe von Ogg-Opus (bzw. WAV bei ADPCM).
- Teilen über Android-Share-Sheet.
- Löschen mit Bestätigung; auf dem Gerät `DISCARD`, falls noch nicht freigegeben.

**Gehört nicht dazu:**

- Transkription (Task_17).
- Upload (Task_18).

## Umsetzungsschritte

1. Audio-Wiedergabe-Paket wählen, Opus-Unterstützung auf Android prüfen.
2. Player-Logik hinter Interface (testbar) implementieren.
3. Detail-Screen implementieren.
4. Teilen und Löschen implementieren.
5. Am Handy prüfen: Wiedergabe mehrerer Aufnahmen, Löschen online/offline.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Player-Logik mit Fake-Backend (Zustände, Seek, Ende).
- Löschen: lokal + `DISCARD` bei Verbindung, Vormerken bei fehlender Verbindung.
- Widget-Tests Detail-Screen.

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Aufnahmen spielen korrekt ab; Seek funktioniert.
- Löschen entfernt die Aufnahme überall bzw. wird nachgeholt.
- Detail-Screen stimmt mit dem Entwurf überein (Screenshot-Abgleich).
- Alle Tests grün.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

- **Pakete:** `just_audio` 0.10.6 (ExoPlayer; Ogg Opus ohne Umweg über MediaPlayer, der Ogg-Opus erst ab Android 10 kann), `share_plus` 13.3.1. Begründung in `docs/architecture.md` (App).
- **Tests (2026-12-03):** Player-Logik mit Fake-Backend (6: Laden, Play/Pause, Position, Seek/±10 s begrenzt, Ende → von vorn, Ladefehler, dispose), Löschen (2: verbunden → DISCARD; offline → vorgemerkt, beim Sync DISCARD und nicht neu geholt), Detail-Screen (5), Ablauf Liste → Detail → Teilen → Löschen → zurück (1). Alle App-Tests grün.
- **Screenshot-Abgleich (hell/dunkel):** `detail_*`, `detail_loeschen_*` entsprechen Screen 4/5 (Zeitanzeige, Slider, ±10 s, Play 64 dp, Chip, TRANSKRIPT, DETAILS, Lösch-Dialog mit Löschen in `error` rechts). Abweichungen: kein „Mehr“-Menü und kein „Erneut hochladen“ (kommt mit Task_18), Transkript als Platzhalter „Noch nicht transkribiert“ (Task_17), Löschen in fester Fußzeile.
- **Offen (Nutzer, Handy nötig):** Wiedergabe mehrerer echter Aufnahmen inkl. Seek, Teilen in eine andere App, Löschen online/offline.
## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Wiedergabe am Handy durch Nutzer offen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Detail-Screen mit Player, Teilen, Löschen (lokal + DISCARD/vorgemerkt), Anbindung an die Liste. Ohne Mehr-Menü und Upload-Knopf (Task_18). Prüfung am Handy offen.
- **Learnings & Stolpersteine:** `TextButton.icon` ist eine Unterklasse → `find.widgetWithText(TextButton, …)` findet ihn nicht. Inhalte am Ende einer `ListView` werden im 800×600-Testfenster nicht gebaut → feste Aktionen in `bottomNavigationBar`. Abläufe mit Datei-I/O nach einem `tap` brauchen viele `runAsync`-Runden.
- **Wichtige Entscheidungen und ihre Gründe:** Löschen immer mit DISCARD (auch wenn schon COMMIT erfolgte: NOT_FOUND ist harmlos) statt Zustandsbuchhaltung; Vormerkliste als JSON-Datei neben den Aufnahmen.
- **Auswirkungen auf Folge-Tasks:** Task_17 ersetzt den Transkript-Platzhalter in `DetailScreen` und die Zeile „Transkription“. Task_18 ergänzt „Erneut hochladen“ (Tonal) links neben Löschen und den Upload-Status-Chip. `DictulaApp` nimmt `audioBackend`/`share` als Testhaken.
- **Hinweise zu Tests und Befehlen:** `flutter test test/player test/sync/deletion_test.dart test/ui/detail_screen_test.dart test/ui/detail_flow_test.dart`; Screenshots wie bisher.
