# Flash-Format: Aufnahme-Log auf dem W25Q128JV (V1) und dem SD-NAND (V2)

> Wann lesen: bevor du `dictula_core/dlog` oder `dictula_core/sdlog`, die Speicher-Simulatoren, das Auslesen über das Protokoll oder Testvektoren unter `tests/vectors/flash/` anfasst. Begründung: `docs/research/Task_06-nor-log-ring.md` (V1), `docs/research/Task_36-sd-nand-log.md` (V2). Version 1/2 gelten für den NOR (V1), Version 3 für das SD-NAND (Abschnitt am Ende).

Version 2 (Notiz-Felder, Task_26; Sektoren mit Version 1 werden weiter gelesen und gelten als abgeschlossene Ein-Segment-Notizen). Alle Zahlen Little Endian. CRC = CRC-32/ISO-HDLC (`crc32_compute`, Check-Wert `0xCBF43926`). „Gesetzt“ heißt bei Markerbytes genau `0x00`; jeder andere Wert gilt als nicht gesetzt.

## Aufteilung

16 MB = 4 096 Sektoren à 4 096 B, jeder Sektor ist ein **Chunk** genau einer Aufnahme. Eine Aufnahme = Chunks mit gleicher `rec_id`, `chunk_idx` 0, 1, 2 …; die Sektoren liegen in beliebiger Reihenfolge im Ring.

## Sektor-Layout

| Offset | Größe | Feld | Geschrieben |
|---|---|---|---|
| 0 | 4 | `magic` = `0x31474C44` („DLG1“) | beim Öffnen |
| 4 | 1 | `version` = 1 | beim Öffnen |
| 5 | 1 | `codec` (0 = Opus, 1 = IMA-ADPCM, 0xEE = Test/Füllmuster) | beim Öffnen |
| 6 | 2 | `hdr_size` = 64 | beim Öffnen |
| 8 | 4 | `sector_seq`, global monoton | beim Öffnen |
| 12 | 4 | `rec_id` | beim Öffnen |
| 16 | 2 | `chunk_idx` | beim Öffnen |
| 18 | 2 | `note_off`: `rec_id` − `note_id` (0 = erstes Segment einer Notiz; Version 1: `0xFFFF`) | beim Öffnen |
| 20 | 4 | `boot_id` | beim Öffnen |
| 24 | 4 | `rtc_ms` (ms seit Boot bei Chunk-Beginn) | beim Öffnen |
| 28 | 4 | `unix_est` (s, 0 = unbekannt) | beim Öffnen |
| 32 | 1 | `time_flags` (Bit 0 = Uhr war synchronisiert) | beim Öffnen |
| 33 | 3 | reserviert `0xFF` | beim Öffnen |
| 36 | 4 | `hdr_crc` = CRC über Bytes 0–35 | beim Öffnen |
| 40 | 1 | `closed` | beim Schließen, nach dem Commit |
| 41 | 1 | `note_end`: Abschlussmarke der Notiz (nur im ersten Chunk ihres letzten Segments) | beim Abschließen der Notiz |
| 42 | 1 | `synced` | bei COMMIT durch den Host |
| 43 | 1 | `discarded` | beim Verwerfen |
| 44 | 4 | `payload_bytes` (Länge des Frame-Stroms im Chunk) | Commit |
| 48 | 4 | `frame_count` | Commit |
| 52 | 4 | `commit_crc` = CRC über `sector_seq`, `payload_bytes`, `frame_count` (12 B) | Commit |
| 56 | 7 | reserviert `0xFF` | – |
| 63 | 1 | `erase_ok` | direkt nach Erase + Blank-Check |
| 64 | 184 | Daten Page 0 | beim Programmieren von Page 0 |
| 248 | 8 | Trailer Page 0 | mit den Daten |
| 256·p | 248 | Daten Page p (p = 1…15) | – |
| 256·p+248 | 8 | Trailer Page p | – |

Nutzkapazität pro Sektor: 184 + 15 × 248 = **3 904 B**.

### Page-Trailer (8 B)

| Offset | Größe | Feld |
|---|---|---|
| 0 | 2 | `fill`: belegte Datenbytes dieser Page (1 … 184 bzw. 248) |
| 2 | 2 | reserviert `0xFFFF` |
| 4 | 4 | CRC über `sector_seq` (4 B), Page-Index (1 B), `fill` (2 B), Daten[0 … fill) |

Jede Page wird **genau einmal** mit Daten und Trailer programmiert (ein Program-Befehl). Pages werden lückenlos von 0 an belegt; nur die letzte Page eines Chunks darf `fill` < Maximum haben.

### Frame-Strom

Der Frame-Strom eines Chunks ist die Verkettung der Page-Daten: `[len u16][payload len B]` …, `len` 1 … 1 024. Frames dürfen Page-Grenzen, aber **keine Sektorgrenzen** überschreiten. Der Strom einer Aufnahme ist die Verkettung der Chunks nach `chunk_idx`.

## Notizen aus Segmenten (Task_26)

Eine Notiz besteht aus einer oder mehreren Aufnahmen („Segmenten“), je eine pro Halten des Tasters. `note_id` ist die `rec_id` ihres ersten Segments; jedes Segment trägt `note_off` = `rec_id` − `note_id`. Dazwischen dürfen verworfene oder fremde `rec_id` liegen. Ist das erste Segment verworfen, bleibt `note_id` trotzdem gleich.

- **Abschluss:** `note_end` (Byte 41) wird im ersten vorhandenen Chunk des **letzten behaltenen** Segments gesetzt (Kurzklick, Zeitfenster, USB, Speicher voll). Byte 41 liegt außerhalb der Header-CRC und wird erst nach `closed` programmiert.
- **Mount:** Jede Notiz ohne `note_end` in einem ihrer Segmente wird an ihrem letzten Segment geschlossen (`dlog_close_dangling_notes`): Ein Neustart, Stromausfall, OTA-Neustart oder Deep Sleep schließt die offene Notiz also immer ab.
- Sektoren mit `version` 1 oder `note_off` = `0xFFFF` gelten als eigene, abgeschlossene Notiz.

## Zustände eines Sektors

| Zustand | Erkennung | Bedeutung |
|---|---|---|
| ERASED (Pool) | Bytes 0–62 = 0xFF, Byte 63 = 0x00 | gelöscht und nachgewiesen |
| DIRTY | kein gültiger Header und nicht ERASED (auch „alles 0xFF ohne `erase_ok`“) | vor Benutzung löschen |
| OPEN | gültiger Header, `closed` nicht gesetzt | wird beschrieben; nach Reboot rekonstruieren |
| CLOSED | gültiger Header, `closed` gesetzt | Daten, noch nicht synchronisiert |
| SYNCED | `synced` gesetzt | darf überschrieben werden |
| DISCARDED | `discarded` gesetzt | darf überschrieben werden |

Übergänge nur durch Programmieren (1 → 0): ERASED → OPEN → CLOSED → SYNCED/DISCARDED → (Erase) → ERASED.

## Schreibreihenfolge

1. **Öffnen:** freien ERASED-Sektor wählen, Header Bytes 0–39 programmieren.
2. **Anhängen:** Frames im RAM-Page-Puffer sammeln; volle Page mit Trailer programmieren. Passt `2 + len` nicht mehr in den Sektor: Chunk schließen, nächsten Chunk öffnen.
3. **Schließen:** Rest-Page programmieren, Commit (44–55), dann `closed`.
4. **Markieren:** `synced` bzw. `discarded` in allen Chunks der Aufnahme, von `chunk_idx` 0 aufsteigend.
5. **Freigeben:** Erase, Blank-Check (ganzer Sektor 0xFF), `erase_ok`.

## Mount (Recovery)

1. Header aller Sektoren lesen und klassifizieren (Tabelle oben). `sector_seq`/`rec_id` des nächsten Schreibvorgangs = Maximum + 1.
2. Gültiger Header mit gültigem Commit → Werte übernehmen. Ohne gültigen Commit → Pages ab 0 lesen bis zur ersten Page mit falscher CRC/`fill`; nur vollständige Frames zählen. Ist der Commit-Bereich noch 0xFF, Commit und `closed` nachprogrammieren.
3. Chunk ohne Frames (Ausfall direkt nach dem Öffnen) → nur im RAM als DIRTY führen, **nicht** markieren: ein `discarded` würde nach Regel 4 die ganze Aufnahme erledigen.
4. Aufnahmen, bei denen irgendein Chunk `synced`/`discarded` ist, gelten als erledigt: Markierung auf alle Chunks vervollständigen (deshalb ist die Reihenfolge beim Markieren egal).

## Eindeutige IDs

`rec_id` und `sector_seq` werden beim Mount aus dem Maximum der vorhandenen Header abgeleitet. Sind alle Sektoren einer alten Aufnahme gelöscht, könnte eine `rec_id` erneut vergeben werden. Die Firmware hält deshalb den nächsten Wert zusätzlich in NVS und setzt ihn mit `dlog_set_id_floor` nach dem Mount.

## Version 3: SD-NAND auf Hardware V2 (Task_36)

Modul `dictula_core/sdlog`. Nach außen gleich: dieselbe `rec_id`-, Notiz- und Frame-Strom-Semantik (LIST/READ/COMMIT unverändert). Alle Zahlen Little Endian, CRC wie oben. Einheit ist der **Block** zu 512 B (logische Blocknummer der Karte, SPI-Modus).

### Aufteilung

| Blöcke | Inhalt |
|---|---|
| 0 | Checkpoint A |
| 1 | Checkpoint B |
| 2 … 127 | reserviert (nicht benutzt) |
| 128 + 128·p … | Segment an Position p, p = 0 … `nseg` − 1, `nseg` = ⌊(Blöcke − 128) / 128⌋ |

Ein **Segment** (64 KB = 128 Blöcke) ist ein Chunk genau einer Aufnahme. Jedes geschriebene Segment bekommt die nächste Sequenznummer `seq` (u32, ab 0, lückenlos) und liegt an Position `seq mod nseg`. Eine Aufnahme belegt aufeinanderfolgende Sequenzen mit `chunk_idx` 0, 1, 2 ….

### Segment-Layout

| Block im Segment | Inhalt |
|---|---|
| 0 | Kopf |
| 1 | Status A |
| 2 | Status B |
| 3 … 127 | Daten (125 Blöcke à 504 B Nutzdaten + 8 B Trailer = **63 000 B** je Segment) |

**Kopf (Block 0), geschrieben beim Öffnen des Segments:**

| Offset | Größe | Feld |
|---|---|---|
| 0 | 4 | `magic` = `0x33474C44` („DLG3“) |
| 4 | 1 | `version` = 3 |
| 5 | 1 | `codec` (wie oben) |
| 6 | 2 | `hdr_size` = 40 |
| 8 | 4 | `seg_seq` |
| 12 | 4 | `rec_id` |
| 16 | 2 | `chunk_idx` |
| 18 | 2 | `note_off` (wie Version 2) |
| 20 | 4 | `boot_id` |
| 24 | 4 | `rtc_ms` |
| 28 | 4 | `unix_est` |
| 32 | 1 | `time_flags` |
| 33 | 3 | reserviert `0x00` |
| 36 | 4 | `hdr_crc` = CRC über Bytes 0–35 |
| 40 | 472 | `0x00` |

Gültig nur mit passender Magic, `version` 3, richtiger CRC und `seg_seq mod nseg` = Position.

**Status (Blöcke 1 und 2), zwei Kopien:**

| Offset | Größe | Feld |
|---|---|---|
| 0 | 4 | `magic` = `0x33534C44` („DLS3“) |
| 4 | 4 | `seg_seq` (muss zum Kopf passen) |
| 8 | 4 | `counter` (1, 2, 3 …; Kopie = Block 1 + ((`counter` − 1) mod 2), also 1 → A, 2 → B) |
| 12 | 1 | `flags`: Bit 0 `closed`, Bit 1 `synced`, Bit 2 `discarded`, Bit 3 `note_end` |
| 13 | 3 | reserviert `0x00` |
| 16 | 4 | `payload_bytes` (Länge des Frame-Stroms im Segment) |
| 20 | 4 | `frame_count` |
| 24 | 4 | `crc` über Bytes 0–23 |
| 28 | 484 | `0x00` |

Es gilt die gültige Kopie mit dem größeren `counter`. Eine neue Fassung wird gelesen, ergänzt und mit `counter` + 1 in die **andere** Kopie geschrieben; Flags werden nur gesetzt, nie gelöscht. `synced`, `discarded` und `note_end` stehen nur im ersten Segment (`chunk_idx` 0 bzw. dem ersten vorhandenen) einer Aufnahme; `closed`, `payload_bytes` und `frame_count` in jedem Segment.

**Datenblock (Blöcke 3 … 127):** Bytes 0–503 Daten, dann Trailer:

| Offset | Größe | Feld |
|---|---|---|
| 504 | 2 | `fill`: belegte Datenbytes (1 … 504), Rest der Daten `0x00` |
| 506 | 2 | Index des Datenblocks im Segment (0 … 124) |
| 508 | 4 | CRC über `seg_seq` (4 B), Index (2 B), `fill` (2 B), Daten[0 … fill) |

Datenblöcke werden lückenlos ab Index 0 belegt; nur der letzte eines Segments darf `fill` < 504 haben. Der Frame-Strom ist wie oben `[len u16][payload]`, `len` 1 … 1 024; Frames dürfen Block-, aber keine Segmentgrenzen überschreiten.

**Checkpoint (Blöcke 0 und 1 der Karte):**

| Offset | Größe | Feld |
|---|---|---|
| 0 | 4 | `magic` = `0x33434C44` („DLC3“) |
| 4 | 1 | `version` = 3 |
| 5 | 3 | reserviert `0x00` |
| 8 | 4 | `counter` (Kopie = Block `counter` mod 2) |
| 12 | 4 | `tail_seq`: erstes Segment der ältesten nicht erledigten Aufnahme (= `next_seq`, wenn keine) |
| 16 | 4 | `next_seq` |
| 20 | 4 | `next_rec` |
| 24 | 4 | `nseg` (passt sie nicht zur Karte, ist der Checkpoint ungültig) |
| 28 | 4 | `crc` über Bytes 0–27 |
| 32 | 480 | `0x00` |

### Schreibreihenfolge

1. **Öffnen** (beim ersten Frame bzw. wenn ein Frame nicht mehr ins Segment passt): nur wenn `next_seq` − `tail_seq` < `nseg`, sonst „voll“. Kopf schreiben.
2. **Anhängen:** Frames im RAM sammeln; volle Datenblöcke in Schüben zu 8 Blöcken schreiben (ein Mehrblock-Befehl).
3. **Schließen:** letzten Teilblock und Rest des Schubs schreiben, dann Status mit `closed`, `payload_bytes`, `frame_count`.
4. **Aufnahmeende:** Checkpoint schreiben.
5. **Markieren** (`synced`, `discarded`, `note_end`): Status des ersten Segments neu schreiben; bei `synced`/`discarded` danach `tail_seq` weiterschieben und Checkpoint schreiben.

Erledigte Segmente werden nie gelöscht, sondern beim nächsten Ringdurchlauf überschrieben. Daten aus älteren Durchläufen fallen an der Sequenz in Kopf, Status und Datenblock-CRC durch.

### Start (Recovery)

1. Checkpoints lesen; es gilt der gültige mit dem größeren `counter`.
2. Ohne gültigen Checkpoint: Ist Position 0 ungültig, aber Position `nseg` − 1 gültig, endet der Ring dort; sonst Binärsuche nach der letzten Position mit der Durchlaufnummer (`seq` div `nseg`) von Position 0. Gelesen wird dann ab der ältesten möglichen Sequenz. Ist auch Position 0 ungültig, ist der Log leer (`next_seq` = 0, `next_rec` = 1).
3. Segmente ab `tail_seq` aufsteigend lesen (Kopf und Status, ein Lesebefehl über 3 Blöcke). Ein Segment gehört dazu, wenn sein Kopf gültig ist und `seg_seq` gleich der erwarteten Sequenz. Vor `next_seq` des Checkpoints werden ungültige Segmente übersprungen (beschädigt), ab `next_seq` beendet das erste ungültige den Ring.
4. Segment ohne gültigen Status: Datenblöcke ab Index 0 lesen bis zum ersten mit falscher CRC oder `fill` < 504 (einschließlich), nur vollständige Frames zählen, Status mit `closed` schreiben. Ein Segment ohne Frames zählt nicht; eine Aufnahme ohne Frames gilt als erledigt.
5. Aufnahmen gruppieren (gleiche `rec_id` in aufeinanderfolgenden Segmenten), `next_rec` = max(Checkpoint, größte `rec_id` + 1), `next_seq` = max(Checkpoint, letztes Segment + 1), `tail_seq` neu bestimmen, Checkpoint schreiben, wenn sich etwas geändert hat. Danach schließt `close_dangling_notes` offene Notizen wie bei Version 2.

Testvektoren: `tests/vectors/flash/format3.{json,h}` (erzeugt von `tools/scripts/gen_flash3_vectors.py`), geprüft in C (`test_sdlog_vectors.c`) und Python (`tests/tools/test_flash3.py`, `uv run dictula flash-inspect <abbild>` liest ein Kartenabbild). Die App liest das Format nicht (nur den unveränderten Frame-Strom über READ).

---
Pflege: Jede Formatänderung erhöht `version`, wird hier zuerst beschrieben und mit Testvektoren in allen Sprachen abgesichert (`AGENTS.md`, Grenzen).
