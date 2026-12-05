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

Vorgehen wie in `Roadmap/AGENTS.md`, Abschnitt 3, Punkt 4: aufarbeiten in `docs/research/Task_24-<thema>.md`. **Aufarbeitung:** (offen)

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

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):**
- **Learnings & Stolpersteine:**
- **Wichtige Entscheidungen und ihre Gründe:**
- **Auswirkungen auf Folge-Tasks:**
- **Hinweise zu Tests und Befehlen:**
