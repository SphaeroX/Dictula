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

- **Stand (2026-12-03, unterbrochen durch Nutzungslimit):** `just_audio` (ExoPlayer, Ogg Opus) und `share_plus` hinzugefügt (Begründung fehlt noch in `docs/architecture.md`). Fertig und grün: `PlayerController` + `AudioBackend` (6 Tests), Löschen mit DISCARD bzw. Vormerken in `pending_discard.json`, Nachholen beim Sync (2 Tests), `DetailScreen` (4 von 5 Widget-Tests grün).
- **Offen:** Widget-Test „Löschen fragt nach …“ findet den Löschen-Knopf nicht (vermutlich liegt er in der `ListView` außerhalb des 800×600-Testfensters und wird nicht gebaut; Lösung prüfen: Knopf in `bottomNavigationBar`/feste Fußzeile wie im Entwurf). Danach: Detail in `app.dart` an `HomeScreen.onOpen` anbinden (Teilen über `SharePlus.instance.share(ShareParams(files: [XFile(path)]))`, Löschen über `SyncController.deleteRecording`), Screenshots hell/dunkel, Doku, Archivierung.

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
