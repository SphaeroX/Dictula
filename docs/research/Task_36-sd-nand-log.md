# Task_36: Aufnahme-Log auf SD-NAND (Flash-Format 3)

> Wann lesen: bevor du `dictula_core/sdlog`, `hal_sd` oder `docs/flash-format.md` (Version 3) änderst.

Stand 2026-12-15. Ziel: Aufnahmen auf V2 stromausfallsicher auf dem SD-NAND (CSNP32GCR01-BOW, 4 GB, MLC, SPI-Modus am ESP32-C6) ablegen. Nach außen (LIST/READ/COMMIT, Frame-Strom) ändert sich nichts.

## 1. Was ein SD-NAND anders macht als der NOR

| Eigenschaft | W25Q128 (V1) | SD-NAND (V2) |
|---|---|---|
| Kleinste Schreibeinheit | 1 Byte, Bits nur 1 → 0 | 512-B-Block (SDHC: Blocklänge fest 512 B), beliebig überschreibbar |
| Löschen | 4-KB-Sektor, explizit | nicht nötig: Der Controller (FTL) bildet logische Blöcke auf freie Flash-Seiten ab |
| Atomarität | Page-Program bricht bitweise ab | nicht zugesichert: Ein abgerissener Block kann alt, neu oder Müll sein |
| Latenz | Page ~0,7 ms, Erase ~45 ms | meist 1–3 ms je Block, aber Garbage Collection im Controller: Busy bis 250 ms je Block (SDHC-Grenze der SD-Spezifikation), selten mehr |
| Ruhestrom | ~1 µA (Deep Power-Down) | 130–250 µA → Lastschalter, außerhalb von Aufnahme und Sync stromlos |
| Kapazität | 16 MB = 4 096 Sektoren | ~3,7 GB nutzbar = ~61 000 Segmente à 64 KB |

Folgerungen:

1. **Keine Bitlöschungen.** Zustandsmarken des Formats 2 (`closed`, `synced` … als einzelne 0x00-Bytes) gehen nicht. Ersatz: ein kleiner **Status-Block je Segment**, der als Ganzes neu geschrieben wird, **abwechselnd in zwei Kopien** (A/B) mit Zähler. Reißt ein Schreibvorgang ab, gilt die andere Kopie mit dem vorigen Stand. Marken sind kumulativ; geht die jüngste verloren, erscheint eine Aufnahme schlimmstenfalls wieder als „nicht synchronisiert“ (App und CLI erkennen sie an der `rec_id` und überspringen sie) oder eine Notiz wird beim nächsten Start ohnehin geschlossen.
2. **Kein RAM-Index pro Sektor.** 61 000 Segmente × 8 B wären 480 KB. Stattdessen ein **Index pro Aufnahme** (nur nicht erledigte, ab dem „Ende“ des Rings) und ein strikt fortlaufender Ring.
3. **Kein Lesen aller Köpfe beim Start.** 61 000 Lesezugriffe à ~1 ms = 1 min. Stattdessen ein **Checkpoint** (A/B) mit `tail_seq`/`next_seq`; beim Start werden nur die Segmente ab `tail_seq` gelesen, also die nicht synchronisierten Aufnahmen und was nach dem letzten Checkpoint geschrieben wurde.
4. **Veraltete Daten erkennen ohne Löschen.** Jede Prüfsumme (Kopf, Status, Datenblock) enthält die Segment-Sequenznummer. Daten aus einem früheren Ringdurchlauf an derselben Stelle haben eine andere Sequenz und fallen durch. Erase/Trim wird nicht gebraucht (im SPI-Modus heikel: nach `sdmmc_erase_sectors` muss die Karte neu initialisiert werden).
5. **Schreiben in Schüben.** Wegen der Latenzspitzen sammelt der Log 8 Blöcke (4 KB ≈ 1,3 s bei 24 kbps) im RAM und schreibt sie mit einem Mehrblock-Befehl (CMD25). Der Recorder puffert ohnehin Frames in einer Queue; die Queue muss eine Spitze von ~250 ms überbrücken (12 Frames). Preis: Bei Stromausfall gehen bis zu 1,3 s der laufenden Aufnahme verloren (V1: ~80 ms).

## 2. Verfahren: strikter Ring mit festen Positionen

- Segment = 128 Blöcke = 64 KB (Vielfaches jeder üblichen Allocation Unit-Teilung, gute Ausrichtung). Block 0 Kopf, Blöcke 1/2 Status A/B, Blöcke 3–127 Daten (je 504 B Nutzdaten + 8 B Trailer) → 63 000 B je Segment (~21 s bei 24 kbps).
- **Position = Sequenz mod Segmentzahl.** Jedes neue Segment bekommt `seq = next_seq++` und liegt an `seq % nseg`. Daraus folgt: Ein Kopf ist nur gültig, wenn seine Sequenz zur Position passt **und** die erwartete ist. Der Kopf eines Segments sagt so ohne Suche, ob es zum aktuellen Durchlauf gehört.
- **Ende des Rings (`tail`)** = erstes Segment der ältesten nicht erledigten Aufnahme. Neue Segmente dürfen nur geschrieben werden, solange `next_seq − tail_seq < nseg`. Eine nie synchronisierte alte Aufnahme blockiert also irgendwann den Ring (wie „Speicher voll“ bei V1) – gewollt: Unsynchronisierte Aufnahmen werden nie überschrieben. Bei 343 h Kapazität ist das praktisch kein Thema.
- Aufnahmen liegen zusammenhängend (es gibt nur einen Schreiber, eine Aufnahme zur Zeit). Frames überschreiten keine Segmentgrenze (wie Format 2), dürfen aber Blockgrenzen überschreiten.
- **Checkpoint** an Block 0/1 des Geräts (A/B, Zähler), geschrieben nach jedem Aufnahmeende, nach Markierungen und nach einem Start mit Reparatur. Der Ring beginnt bei Block 128.
- **Ohne gültigen Checkpoint** (frische Karte oder beide Kopien defekt): Der Kopf des Rings wird per Binärsuche über die Durchlaufnummer (`seq / nseg`) gefunden, danach der ganze Ring gelesen (einmalig langsam, nur im Fehlerfall).

Alternativen und warum nicht:

| Alternative | Grund dagegen |
|---|---|
| FAT32 + Dateien (ReSpeaker Clip) | nicht stromausfallsicher ohne Journal, braucht RAM für FAT-Puffer, Handy/CLI lesen ohnehin über das Protokoll |
| NOR-Emulation (Format 2 auf Blöcken nachbilden) | Index 480 KB, Start liest alle Köpfe, Bitmarken per Read-Modify-Write reißen genauso ab |
| Freie Segmentwahl statt striktem Ring | Kopf nur per Vollscan auffindbar; Gewinn (alte Aufnahme blockiert nicht) bei 343 h irrelevant |
| Journal-Region für Zustände | Journal muss beim Umlauf noch gültige Einträge retten (Kompaktierung) – Status-Blöcke A/B sind einfacher und genauso sicher |
| Teilblock sofort schreiben und später überschreiben | spart Audio bei Stromausfall, aber jeder Überschreibvorgang kann den Block abreißen und schon Geschriebenes zerstören |

## 3. Stromausfall: was passieren kann und wie der Start reagiert

| Abriss während | Zustand danach | Start |
|---|---|---|
| Kopf eines neuen Segments | Kopf ungültig (oder alter Kopf mit falscher Sequenz) | Ring endet davor; die Aufnahme bis zum vorigen Segment bleibt |
| Datenblöcke | Blöcke ab dem abgerissenen haben falsche CRC | Segment ohne gültigen Status: Datenblöcke ab Block 3 lesen bis zur ersten falschen CRC, nur vollständige Frames zählen, Status „geschlossen“ nachschreiben |
| Status beim Schließen | andere Kopie ungültig (erste Statusschreibung) | wie oben: aus den Datenblöcken rekonstruieren |
| Status beim Markieren | andere Kopie gilt (Stand vor der Marke) | Aufnahme erscheint wieder; Marke fehlt, Daten intakt |
| Checkpoint | andere Kopie gilt | älteres `tail` → Start liest etwas mehr; nichts geht verloren |
| MLC-Paired-Page: ein früher geschriebener Block wird mitbeschädigt | CRC des Blocks falsch | READ meldet CRC-Fehler für genau diese Aufnahme; ein beschädigter Kopf mitten im Ring wird übersprungen. Risiko K2, Test am Gerät (Task_37); bei Fehlern auf das SLC-Teil wechseln |

Testorakel (Host): ein Block-Simulator (`tests/firmware/support/blk_sim.c`) zählt geschriebene Blöcke und schneidet nach N Blöcken den Strom ab; der abgerissene Block ist wahlweise alt, neu oder Müll. Für jedes N eines Szenarios (Aufnahmen, Markierungen, Notizende, Umlauf) gilt nach dem Neustart: Jede vorher beendete Aufnahme ist vollständig da oder (bei abgerissener Marke) noch nicht erledigt; die laufende Aufnahme ist ein Präfix ganzer Frames; eine neue Aufnahme lässt sich schreiben und wieder lesen; keine `rec_id` wird doppelt vergeben.

## 4. Speicheranzeige

STATUS meldet `sectors_*` als u16. Auf V2 zählen dieselben Felder Segmente à 64 KB (61 424 passen in u16); die App rechnet mit `hw` die Größe um und mit der eingestellten Opus-Bitrate die freie Zeit (Bytes/s ≈ kbps × 125 + 100 für die Längenpräfixe). Eine eigene Protokolländerung ist dafür nicht nötig, die Bedeutung wird in `docs/protocol.md` beschrieben.

## 5. Start-Dauer (gerechnet)

Ein Segmentkopf mit beiden Status-Blöcken ist ein Lesebefehl über 3 Blöcke (~1–2 ms bei 20 MHz SPI). 1 h unsynchronisiertes Audio bei 24 kbps = ~170 Segmente ≈ 0,3 s. Dazu Karteninitialisierung (~100–300 ms nach dem Einschalten). Der Start nach Deep-Sleep-Wecken bleibt damit unter einer halben Sekunde, solange regelmäßig synchronisiert wird.

## Quellen

- SD Association, Physical Layer Simplified Specification (Teil 1): Blocklänge 512 B bei SDHC/SDXC, SPI-Modus (CMD17/18/24/25), Busy-Zeiten beim Schreiben, Allocation Units. https://www.sdcard.org/downloads/pls/
- Espressif, ESP-IDF SD SPI Host Driver (ESP32-C6): `sdspi_host`, `sdmmc_read_sectors`/`sdmmc_write_sectors`, max. 20 MHz. https://docs.espressif.com/projects/esp-idf/en/latest/esp32c6/api-reference/peripherals/sdspi_host.html
- Linux MTD, UBIFS-Dokumentation („unstable bits“, Paired Pages bei MLC). http://www.linux-mtd.infradead.org/doc/ubifs.html
- Task_29: `docs/research/Task_29-hardware-v2-bauteile.md`, Abschnitt 3 (Teilewahl, Lastschalter, Vorschlag Format 3).
- Task_06: `docs/research/Task_06-nor-log-ring.md` (Format 1/2, gleiche Recovery-Grundsätze).
