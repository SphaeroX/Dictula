# Task_06: Flash-Log-Ring (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_06.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Aufnahmen werden stromausfallsicher in einem eigenen Log-Ring auf dem 16-MB-Flash gespeichert. Der Ring überlebt Stromausfall an jeder Stelle mit maximal einer Page Verlust und gibt Platz nur für synchronisierte oder verworfene Aufnahmen frei.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_03 archiviert (SPI-Flash-HAL). Unabhängig von Task_04/05, aber in Nummernreihenfolge danach.
- **Relevantes Vorwissen:** `docs/architecture.md`, Abschnitt Speicher. W25Q128: 4-KB-Sektoren, 256-B-Pages, Page-Program bis ~3 ms, Sector-Erase bis ~400 ms. Format-Spezifikation gehört nach `docs/flash-format.md`.

## Umfang

**Gehört dazu:**

- Sektor-Header (Magic, Version, monotone `sector_seq`, `rec_id`, `chunk_idx`, `boot_id`, `rtc_ms`, geschätzte Unix-Zeit, Codec-ID, Header-CRC), Frames `[len16][payload]`, Commit-Feld beim Schließen.
- Zustände als Bit-Clears: OPEN → CLOSED → SYNCED → DISCARDED.
- Recovery-Scan beim Kaltstart, Index im RAM.
- Vorlösch-Pool (Ziel ≥ 64 Sektoren) mit Auffüllen im Leerlauf.
- Ring-Regel: nur SYNCED/DISCARDED werden überschrieben; sonst „Speicher voll“.
- API: Aufnahme öffnen/anhängen/schließen, Aufnahmen auflisten, lesen, als SYNCED/DISCARDED markieren, Füllstand.
- NOR-Flash-Simulator für Host-Tests mit Stromausfall-Injektion.

**Gehört nicht dazu:**

- Codec (Task_07).
- Index im RTC-Memory über Deep Sleep (Task_10).

## Research vorab

Vom Nutzer für diesen Task gewählt. Vor dem ersten Code (aber nach der `RUN_`-Umbenennung) wird die Theorie aufgearbeitet. Erst wenn die Aufarbeitung steht, beginnen die Umsetzungsschritte.

- **Zu klärende Fragen:** Wie verhalten sich NOR-Flash (W25Q128) bei Stromausfall während Page-Program und Sector-Erase (teilweise programmierte Bits, „weiche“ Bits)? Welche Header-/Commit-Strategie ist robust (Double-Write, Sequenznummern, CRC-Abdeckung)? Wie erkennt man halb gelöschte Sektoren zuverlässig? Wie vergleichen sich bewährte Designs (z. B. Log-strukturierte FS, Ring-Logger in Zephyr/ESP-IDF)? Welche Timings sind für die Echtzeitfähigkeit realistisch?
- **Vorgegebene Quellen / Normen / Referenzwerte:** keine vorgegeben; Ausgangspunkt sind die Quellen in `docs/architecture.md`.
- **Freigabe durch den Nutzer vor der Umsetzung:** nein – nur informieren, wenn das Ergebnis vom Plan dieses Tasks abweicht

Vorgehen:

1. Recherchieren (Websuche, Fachliteratur, Dokumentation, Papers). Quellen mit Link notieren; keine Formel ohne Quelle oder eigene Herleitung übernehmen.
2. Die Theorie in `docs/research/Task_06-<thema>.md` aufarbeiten: Modell und Formeln mit Einheiten, betrachtete Varianten mit Vor- und Nachteilen, gewählter Ansatz mit Begründung, Gültigkeitsgrenzen und Annahmen, numerische Fallstricke.
3. **Testorakel ableiten:** Referenzwerte, analytische Lösungen, Grenzfälle oder Erhaltungsgrößen festhalten, gegen die die Tests in `tests/` prüfen. Die Tests prüfen gegen diese Werte, nicht gegen die eigene Implementierung.
4. Weicht das Ergebnis vom Plan dieses Tasks ab, Umsetzungsschritte und Akzeptanzkriterien anpassen und den Nutzer informieren, bevor Code entsteht. Ist oben eine Freigabe verlangt, die Aufarbeitung dem Nutzer vorlegen und erst nach seiner ausdrücklichen Zustimmung mit der Umsetzung beginnen.
5. Link auf die Aufarbeitung hier eintragen: **Aufarbeitung:** `docs/research/Task_06-nor-log-ring.md`

## Umsetzungsschritte

1. Format in `docs/flash-format.md` spezifizieren (Byte-Layout, Zustandsbits, Recovery-Regeln).
2. NOR-Simulator in `tests/firmware/` bzw. als Test-Hilfsmodul bauen (1→0-Semantik, Erase auf 0xFF, Stromausfall nach N Operationen, halb programmierte Bytes).
3. Ring in `dictula_core/dlog` testgetrieben implementieren.
4. Pool-Verwaltung und Füllstand implementieren.
5. HAL-Anbindung an den W25Q128 (Deep-Power-Down-Befehle vorbereiten).
6. HIL-Test am Gerät: Flash mit Testdaten füllen, Reset während Schreiben, Recovery prüfen.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Stromausfall an jeder Schreibposition einer Beispielaufnahme: danach Recovery ohne Korruption, Verlust ≤ 1 Page.
- Ring-Umlauf, Speicher-voll-Verhalten, Freigabe nur von SYNCED/DISCARDED.
- Header-CRC-Fehler werden erkannt; halb gelöschter Sektor wird erkannt.
- Recovery-Scan von 4096 Sektoren im Simulator.

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Alle `dlog`-Host-Tests grün, inklusive Stromausfall-Matrix.
- Am Gerät: 16 MB mit Testmuster füllen und vollständig mit CRC zurücklesen; Reset während Schreiben führt zu sauberem Recovery (im Task protokolliert).
- `docs/flash-format.md` beschreibt das Format vollständig.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

- Research ergab keine Abweichung vom Plan; konkretisiert: Lösch-Nachweis über Marker-Byte nach Blank-Check (AN500: 0xFF beweist nichts), Page-Trailer-CRC statt CRC pro Frame (3 % statt 10 % Overhead).
- Host: 17 `dlog`-Tests grün, Stromausfall-Matrix mit 4 Zufallsvarianten je Operation. Beim ersten Lauf gefundener Fehler: Ein leerer Chunk nach Ausfall wurde `discarded` markiert und hat über die Reparaturregel die ganze Aufnahme verworfen → leere Chunks gelten jetzt nur als DIRTY.
- Gerät (2026-12-02): NORTEST 16 MB OK, Mount 191 ms, Reset während des Schreibens 3× sauber recovered (Details `docs/hardware/bring-up.md`). Auf dem Gerät liegen danach 4 Testaufnahmen (codec 0xEE).

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** `dictula_core/dlog` (Mount/Recovery, Aufnahme begin/append/end, Auflisten, Lesen mit Offset und Page-CRC-Prüfung, synced/discarded, Pool), NOR-Simulator `tests/firmware/support/nor_sim.c`, HAL Read/Program/Erase/Deep-Power-Down, `main/storage.c` mit Entwicklungsbefehlen (`NORTEST`, `DLOGFILL n`, `DLOGSTAT`, `DLOGPOOL n`), CLI `dictula console`. Format v1 in `docs/flash-format.md`. Zusätzlich `dlog_set_id_floor` (eine rec_id darf nach dem Löschen alter Sektoren nicht erneut vergeben werden; NVS-Anbindung folgt in Task_07).
- **Learnings & Stolpersteine:** `pdMS_TO_TICKS(5)` war bei 100-Hz-Tick 0 → Task-Watchdog; jetzt `CONFIG_FREERTOS_HZ=1000`. Neue `sdkconfig.defaults`-Werte greifen erst nach Löschen von `firmware/sdkconfig`. Für Resets über USB-Serial-JTAG den Port mit Standard-DTR/RTS öffnen (sonst kommen danach keine Daten), für normale Befehle mit DTR/RTS = 0 (kein Reset). Reparaturregeln immer mit der Ausfall-Matrix prüfen.
- **Wichtige Entscheidungen und ihre Gründe:** Sektor = Chunk einer Aufnahme (einfache Freigabe, kein GC). Zustände als eigene Marker-Bytes außerhalb der Header-CRC. RAM-Index 12 B × 4096 = 48 KB statisch. Markieren in beliebiger Reihenfolge, Mount vervollständigt. Pool-Ziel 64 Sektoren; bei leerem Pool löscht `dlog_rec_append` inline (bis 400 ms).
- **Auswirkungen auf Folge-Tasks:** Task_07: `dlog_rec_*` aus einem Writer-Task aufrufen, Puffer ≥ 4 KB wegen möglichem Inline-Erase; `storage_maintain()` im Leerlauf; `next_rec` in NVS sichern und mit `dlog_set_id_floor` setzen. Task_08: `LIST` über `dlog_rec_next`, `READ` über `dlog_read` (sequentieller Lesecache), `COMMIT` → `dlog_mark_synced`; Debugbefehle hängen vorläufig an der Kommandozeile von `pcm_dump.c`. Task_09/10: `hal_nor_power_down()` vor dem Sleep.
- **Hinweise zu Tests und Befehlen:** `ctest -R dlog` (< 1 s); Gerät: `uv run dictula console --port COM5 DLOGSTAT --until "DLOGSTAT recs" --timeout 60`. `NORTEST` löscht alle Aufnahmen.
