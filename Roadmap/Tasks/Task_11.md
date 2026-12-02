# Task_11: BLE-Transport

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_11.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Das Sync-Protokoll läuft zusätzlich über BLE: Das Gerät lässt sich sicher koppeln, advertised nur bei Bedarf, und der PC kann per BLE dieselben Befehle ausführen wie per USB. Der Durchsatz ist gemessen.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_08 archiviert (Protokoll). Task_09/10 sind archiviert (Nummernreihenfolge) – Advertising-Fenster müssen mit den Sleep-Modi zusammenspielen.
- **Relevantes Vorwissen:** `docs/architecture.md`, Abschnitt Transfer. NimBLE; 2M PHY, DLE, MTU 247; LE Secure Connections mit Bonding (Just Works), Pairing-Fenster nur per physischer Geste.

## Umfang

**Gehört dazu:**

- GATT-Service mit Characteristics für Befehle (Write) und Antworten/Daten (Notify), alle mit Verschlüsselung.
- Bonding, Accept-List, Pairing-Fenster per Geste (z. B. Dreifachklick oder 5 s halten bei USB; Geste festlegen und dokumentieren).
- Advertising nur bei Bedarf: 60 s nach Aufnahmeende, nach Kurzklick, bei USB; sonst Radio aus.
- Protokoll-Transport-Adapter BLE (Fragmentierung auf MTU, Flusskontrolle).
- PM-Lock bzw. Light-Sleep-Kompatibilität während Verbindung.
- CLI: BLE-Transport (bleak) für `pull`, `status`, `config`, `set-time`; Durchsatz-Messung.

**Gehört nicht dazu:**

- App (Task_12 ff.).
- Wi-Fi (Nicht-Ziel).

## Umsetzungsschritte

1. GATT-Layout in `docs/protocol.md` ergänzen.
2. NimBLE konfigurieren (PHY, DLE, MTU, Sicherheit).
3. Transport-Adapter implementieren, Fragmentierung im Kern host-testbar halten.
4. Pairing-Geste in der FSM ergänzen, Bond-Verwaltung (Löschen per Geste oder Befehl).
5. Advertising-Fenster an FSM und Sleep-Modi anbinden.
6. CLI-BLE-Transport, Durchsatz mit 5 MB Testdaten messen (PC) und notieren.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Host-Tests der Fragmentierung/Reassemblierung (verschiedene MTUs, Verlust einer Notification → Fehler/Retry per Offset).
- FSM-Tests für Pairing-Geste und Advertising-Fenster.
- pytest: CLI-BLE-Transport gegen einen simulierten Transport mit den Protokoll-Testvektoren.

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Ungekoppeltes Gerät verweigert Zugriff auf alle Characteristics; nach Pairing-Geste ist Koppeln möglich.
- `dictula pull --ble` holt Aufnahmen identisch zu USB (gleiche CRCs).
- Durchsatz gemessen und notiert; Abbruch der Verbindung → Fortsetzen per Offset funktioniert.
- Kein Advertising außerhalb der definierten Fenster (Log/Scanner belegt).
- Alle Tests grün.

## Offene Fragen / Annahmen

- Durchsatz am Android-Zielhandy wird erst in Task_13 gemessen. Liegt er dort deutlich unter 30 kB/s, mit dem Nutzer über den Wi-Fi-Turbo (aktuell Nicht-Ziel) sprechen.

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
