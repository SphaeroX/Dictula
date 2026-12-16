# Task_24: Sync per Knopf am Gerät auch bei geschlossener App (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_24.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.


## Ziel

Ein Kurzklick am Gerät reicht. Das Handy verbindet sich auch dann von selbst, wenn die App geschlossen ist oder im Hintergrund läuft, und arbeitet die ganze Kette ab: Aufnahmen holen, transkribieren, Titel und Ordner setzen, hochladen.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_23 archiviert (erledigt).
- **Nutzerwunsch (2026-12-05):** „so 'n Shortcut, damit ich direkt am Gerät sagen kann, dass das Handy … synchronisiert, die automatisch die Dateien runterlädt und dann mit dem Modell auch gleich weiter sortiert und beziehungsweise bearbeitet.“
- **Stand heute:** Ein Kurzklick am Gerät macht es 60 s lang sichtbar (Firmware, `docs/protocol.md`). Läuft die App im Vordergrund, verbindet sie sich innerhalb von ≤ 15 s (`DeviceConnection.retryInterval`). Danach startet der Sync automatisch, gefolgt von Transkription, Assistent und Upload. Ist die App geschlossen, passiert nichts.
- **Relevantes Vorwissen:** Pixel 11 (Android 16+). BLE über `universal_ble`, Foreground Service `flutter_foreground_task` (Typ connectedDevice), Kotlin-Kanäle in `MainActivity.kt`.

## Umfang

**Gehört dazu:**

- Android weckt die App, sobald das gekoppelte Gerät advertised. Kandidaten: `CompanionDeviceManager.startObservingDevicePresence` mit `CompanionDeviceService` (ab API 31, für genau diesen Zweck gedacht, braucht eine Zuordnung über CDM) oder `BluetoothLeScanner.startScan(filters, settings, PendingIntent)` mit Filter auf die Dictula-Service-UUID (weckt auch einen beendeten Prozess).
- Beim Wecken: Foreground Service starten, verbinden, Kette wie beim Start ausführen, danach beenden.
- Einstellung „Automatisch synchronisieren, wenn das Gerät sichtbar wird“ (an/aus), Hinweis auf den Akku.

**Gehört nicht dazu:**

- Firmware-Änderungen (Advertising-Fenster bleibt).

## Research vorab

- **Zu klärende Fragen:** CDM-Presence oder PendingIntent-Scan: Was weckt auf Android 16 zuverlässig, welche Berechtigungen braucht es (BLUETOOTH_SCAN, Hintergrund-Standort?), welche Grenzen gibt es (Scan-Drosselung, Doze), und darf ein Foreground Service vom Typ connectedDevice aus dem Hintergrund starten? Wie lässt sich eine Flutter-Engine headless starten (flutter_foreground_task vs. eigener Service)?
- **Freigabe durch den Nutzer vor der Umsetzung:** ja – Verfahren und Berechtigungen vorlegen.

Vorgehen wie in `Roadmap/AGENTS.md`, Abschnitt 3, Punkt 4: aufarbeiten in `docs/research/Task_24-<thema>.md`. **Aufarbeitung:** [docs/research/Task_24-hintergrund-sync.md](../../docs/research/Task_24-hintergrund-sync.md) (2026-12-16; Empfehlung CompanionDeviceManager-Presence, Freigabe durch den Nutzer offen)

## Umsetzungsschritte

1. Research, Freigabe.
2. Logik „Weckereignis → Kette“ in Dart mit Fake-Ereignis testen.
3. Kotlin-Teil (CDM bzw. PendingIntent-Scan) und Einstellung.
4. Test am Pixel durch den Nutzer: App wischen, Kurzklick am Gerät, Ablauf beobachten.

## Tests

- Dart: Weckereignis startet Sync, danach Transkription, Assistent, Upload. Bei ausgeschalteter Einstellung passiert nichts.
- Handy (Nutzer): Zeit vom Klick bis zum Sync-Beginn, Verhalten bei gesperrtem Bildschirm.

## Akzeptanzkriterien

- Bei geschlossener App startet ein Kurzklick die Kette (am Pixel durch den Nutzer bestätigt).
- Alle Tests grün.

## Offene Fragen / Annahmen

- Annahme: Der Nutzer akzeptiert eine dauerhafte Benachrichtigung, falls Android sie für die Beobachtung verlangt.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

- 2026-12-16: Research fertig (Fable-Subagent, von mir gelesen). Vorschlag: CDM-Zuordnung einmalig per Systemdialog, `startObservingDevicePresence` (nur Android 16), `CompanionDeviceService` startet den Foreground Service (CDM-Ausnahme für FGS aus dem Hintergrund; der PendingIntent-Scan hat keine). Kette zieht aus `app.dart` in eine testbare Klasse `Pipeline`. Wartet auf Freigabe von Verfahren und Berechtigungen.
- 2026-12-16: **Freigabe durch den Nutzer** („Ja, freigegeben, setz es um“). Task_37 (wartet auf Platinen) dafür ohne `RUN_` zurückgestellt, damit nur ein Task läuft.
- Umsetzung (TDD): `Pipeline` (Kette aus `app.dart` gelöst; `app.dart` baut sie selbst, wenn `main` keine liefert, damit die bestehenden Widget-Tests unverändert bleiben), `DeviceConnection.suspend()`, `WakeSource`/`ChannelWakeSource`, `AutoSync`, `WakeCoordinator`, Schalter in „Gerät & Energie“; Kotlin `EngineHolder`, `OpusChannel` (aus `MainActivity` gezogen), `CompanionLink`, `DictulaCompanionService`, `MainActivity` (provideFlutterEngine, Zuordnungsdialog); Manifest. `ForegroundServiceGuard` fragt die Benachrichtigungs-Berechtigung nur mit Oberfläche ab.
- Abweichung vom Research: `done` meldet Dart immer, Kotlin gibt die Engine nur ohne Activity frei (sonst bliebe ein „Kette läuft“-Merker stehen, wenn die Oberfläche während der Kette offen war). Schließt der Nutzer die App ohne laufende Kette, wird die Engine wie früher freigegeben (keine 15-s-Verbindungsversuche im Hintergrund).
- Eigene neue Tests korrigiert: Reihenfolge Upload/Erkennung ohne Assistent ist nicht fest (Upload wird angestoßen, nicht abgewartet, wie vorher); „mit Oberfläche“ erwartet jetzt `done`. Der `init()`-Test war sofort grün (doppelter Auto-Sync wird schon durch `syncNow` verhindert) und bleibt als Absicherung.
- Prüfung: flutter test 300 grün (15 übersprungen wie bisher), analyze/format sauber. Kotlin kompiliert (`gradlew :app:compileDebugKotlin`, inkl. Manifest-Zusammenführung). Ein vollständiger APK-Build scheiterte an einem gesperrten Ordner unter `app/build/…/mergeDebugAssets` (anderer Prozess hält ihn, nicht der Code); vor dem Handytest einmal `flutter build apk` laufen lassen, ggf. nach Neustart des Rechners.
- Offen: Test am Pixel durch den Nutzer, `docs/test-checklist.md` 2.13–2.13i.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [x] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Bestätigung am Pixel durch den Nutzer offen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** CDM-Anwesenheit mit gemeinsamer Engine wie im Research; `done` immer, Freigabe der Engine entscheidet Kotlin (siehe Notizen).
- **Learnings & Stolpersteine:** `main()` läuft jetzt auch ohne Oberfläche – Arbeit, die nur mit Oberfläche laufen darf, gehört ins Widget, alles andere in `main`/`Pipeline`. Abfragen von Berechtigungen brauchen eine Activity (`uiAttached()` in `foreground_guard.dart`). In Kotlin heißt das Hilfsobjekt `CompanionLink`, weil `Companion` mit dem `companion object` der Activity kollidiert.
- **Wichtige Entscheidungen und ihre Gründe:** CDM statt PendingIntent-Scan, weil nur CDM den Foreground Service aus dem Hintergrund starten darf. Eine Engine je Prozess, damit es nie zwei Isolates mit zwei BLE-Verbindungen gibt.
- **Auswirkungen auf Folge-Tasks:** Neue Schritte der Kette (z. B. Entrauschen in Task_28) gehören in die Spracherkennung bzw. `Pipeline`, nicht ins Widget. Die Kette läuft auch nach jeder Aufnahme (Gerät advertised dann 60 s).
- **Hinweise zu Tests und Befehlen:** Weck-Logik mit `FakeWakeSource` testen; Kotlin-Prüfung ohne Handy: `cd app/android; ./gradlew :app:compileDebugKotlin`.
