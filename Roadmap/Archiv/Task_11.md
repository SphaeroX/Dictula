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

- **Geste festgelegt:** Dreifachklick (3 Kurzklicks in 1,5 s) öffnet das Pairing-Fenster für 120 s; `BLEPAIR`/`BLEUNPAIR` über USB für die Entwicklung. Spezifikation: `docs/protocol.md` (Transport BLE).
- Host: `test_ble_policy` (9 Tests: Fenster, Dreifachklick, Autorisierung); pytest `test_transport.py` (MTU-Stückelung, verlorene Notification → Wiederholung, Pipelining mit verlorener Antwort) – 79 Python-Tests grün.
- Gerät (2026-12-03, Windows/Intel-BT): ungekoppelter Zugriff → HELLO unbeantwortet (verschlüsselte Characteristic); Pairing ohne Fenster → „encrypted=1 bonded=0“ → Gerät trennt; Pairing im Fenster → `status --ble --pair` ok; gebondeter Reconnect nach Neustart ohne Fenster → ok (Security-Request). `pull --ble` 5,25 MB: CRCs identisch zu USB; 13,4 KB/s sequentiell, **50,5 KB/s mit Pipelining**; Abbruch nach 20 s (761 856 B) → Fortsetzen → CRC gleich, COMMIT ok. Advertising-Fenster: ohne Fenster Stack aus und per Scanner unsichtbar; nach BLECLICK sichtbar; nach 66 s wieder unsichtbar, Stack aus; Heap nach Stack-Neustart unverändert (86 260 B frei).
- Probleme unterwegs: Heap reichte nicht (BT-Controller braucht ~30 KB am Stück) → Index gepackt, Stacks/Puffer verkleinert; blockierende HCI-Aufrufe verklemmten den Host → nur noch Vorgaben beim Stackstart und nicht blockierende Aufrufe; Windows behielt nach abgelehntem Pairing einen Bond → `--pair` entfernt ihn zuerst.
- Offen (Nutzer): Dreifachklick am echten Button; Durchsatz am Android-Handy (Task_13).

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** GATT-Service (CMD verschlüsselt, RSP Notify), Bonding mit Pairing-Fenster (Dreifachklick/`BLEPAIR`), Advertising nur in Fenstern mit Stack-Abschaltung, BLE-Bytestrom-Adapter (`sync_ble_feed`, MTU-Stückelung mit ENOMEM-Rückstau), CLI `--ble/--pair`, `ble-scan`, Pipelining für `pull`. Abweichung: kein 2M-PHY (Abbrüche mit Intel-Adapter); DLE nur als Default-Vorgabe.
- **Learnings & Stolpersteine:** Siehe `docs/architecture.md` (BLE): keine blockierenden HCI-Aufrufe, RAM-Grenzen, Security-Request. Windows: Write-Without-Response auf verschlüsselte Characteristic verschwindet still; ein abgelehnter Bond bleibt auf Windows-Seite liegen. Nach dem Flashen und beim Stack-Neustart braucht Windows ein paar Sekunden für den Reconnect.
- **Wichtige Entscheidungen und ihre Gründe:** BLE als Bytestrom mit demselben Rahmen-Parser wie USB (keine eigene Fragmentierungsschicht). Durchsatz über Pipelining im Client statt über Verbindungsparameter-Anfragen in der Firmware (risikoärmer).
- **Auswirkungen auf Folge-Tasks:** Task_12/13 (App): UUIDs und Regeln aus `docs/protocol.md`; App muss vor dem ersten Zugriff koppeln (Android `createBond`) und READ pipelinen (6 Anfragen), sonst ~13 KB/s. Nach Kurzklick/Aufnahme ist das Gerät 60 s sichtbar; danach braucht es einen Kurzklick. Advertising-LED nur im Pairing-Fenster (Task_15/16 kann das anzeigen). Der Heap ist knapp: neue Features vorher mit `BLESTAT`-Heap-Log prüfen.
- **Hinweise zu Tests und Befehlen:** `ctest -R ble_policy`, `uv run pytest tests/tools/test_transport.py`; Gerät siehe `docs/testing.md` (BLEPAIR, status/pull --ble, BLEUSB/BLECLICK).
