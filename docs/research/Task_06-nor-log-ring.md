# Research Task_06: Stromausfallsicherer Log-Ring auf NOR-Flash (W25Q128JV)

> Wann lesen: bevor du `dictula_core/dlog`, `docs/flash-format.md` oder den NOR-Simulator änderst.

## 1. Bauteil-Kennwerte (W25Q128JV, Datenblatt Rev M)

Quelle: [Winbond W25Q128JV Rev M](https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/7161/256_W25Q128JV.pdf), Tabellen 9.4–9.6.

| Größe | typ | max |
|---|---|---|
| Page Program tPP (256 B) | 0,4 ms | 3 ms |
| Sector Erase tSE (4 KB) | 45 ms | 400 ms |
| Block Erase 64 KB | 150 ms | 2 000 ms |
| Deep Power-Down tDP / Release tRES1 | – | 3 µs / 3 µs |
| Strom Standby / Power-Down | ~10 µA / 1 µA | 60 µA / 20 µA |
| Strom Program/Erase | 20 mA | 25 mA |

Lebensdauer ≥ 100 000 Lösch-Zyklen pro Sektor, Retention > 20 Jahre. Erase/Program-Suspend (75h/7Ah) existiert; Stromausfall während Suspend kann den Bereich korrumpieren (wird nicht genutzt).

## 2. Verhalten bei Stromausfall

- **Unterbrochenes Löschen** ([Renesas AN500](https://www.renesas.com/en/document/apn/nor-flash-memory-erase-operation), §5–6): Erase besteht aus Vorprogrammieren (alles 0), Löschen und Recovery (Nachprogrammieren über-gelöschter Zellen). Abbruch hinterlässt einen „undefinierten Zustand“; der Sektor **kann komplett 0xFF lesen und trotzdem nicht ordentlich gelöscht sein** (fehlende Marge, über-gelöschte Zellen, die Nachbarbits verfälschen). Gegenmittel laut AN500: Löschabsicht/-abschluss markieren und nach Reset neu löschen.
- **Unterbrochenes Programmieren:** Zellen bleiben auf Zwischenpegeln, Bits lesen evtl. inkonsistent. Nur eine Prüfsumme über den Datensatz entscheidet über Gültigkeit (Schluss aus demselben Mechanismus; keine Herstellernote gefunden).
- Ein 0xFF-Lesewert allein beweist also nichts – weder „gelöscht“ noch „unbeschrieben“.

## 3. Bewährte Muster

| Design | Technik | Quelle |
|---|---|---|
| littlefs | Commit gilt erst mit zuletzt geschriebener CRC; Revisionszähler; prüft, dass der nächste Programmierbereich gelöscht ist | [DESIGN.md](https://github.com/littlefs-project/littlefs/blob/master/DESIGN.md) |
| ESP-IDF NVS | Seitenzustände nur per Bit-Clear; Header-CRC ohne Zustandsfeld; Sequenznummer pro Seite; unterbrochenes Löschen wird beim Boot vollendet | [NVS-Doku](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/storage/nvs_flash.html) |
| Zephyr NVS/ZMS | Daten zuerst, dann Eintrag mit CRC; Close- und GC-done-Marker; Leerprüfung gegen Erase-Wert | [Zephyr NVS](https://docs.zephyrproject.org/latest/services/storage/nvs/nvs.html), [ZMS](https://docs.zephyrproject.org/latest/services/storage/zms/zms.html) |
| Zephyr FCB | Sektor-Header mit Magic und monotoner ID; Eintrag Länge, Daten, Prüfsumme zuletzt | [FCB](https://docs.zephyrproject.org/latest/services/storage/fcb/fcb.html) |

Gemeinsamer Kern: monotone Bit-Clear-Zustände, Sequenznummer pro Sektor, CRC/Commit **nach** den Daten, gelöschten Zustand aktiv nachweisen statt 0xFF zu vertrauen.

## 4. Gewählter Ansatz (Details in `docs/flash-format.md`)

1. **Sektor = Chunk einer Aufnahme**, selbstbeschreibender 64-B-Header (Magic, Version, `sector_seq`, `rec_id`, `chunk_idx`, Zeitbasis, Codec) mit CRC-32 über die unveränderlichen Felder; Zustandsbytes und Commit liegen außerhalb der CRC.
2. **Zustände als eigene Bytes** (`closed`, `synced`, `discarded`), gesetzt = genau `0x00`. Ein Wert ≠ 0x00/0xFF (abgebrochenes Programmieren) gilt als *nicht gesetzt*: Das ist die sichere Richtung (Daten bleiben erhalten) und wird beim nächsten Mount nachprogrammiert.
3. **Seiten mit Trailer-CRC**: jede 256-B-Page wird genau einmal komplett programmiert (Daten + Trailer `fill`, CRC-32 über `sector_seq`, Page-Index, `fill`, Daten). Die erste Page mit falscher CRC beendet den Chunk → Verlust höchstens die Page, die gerade programmiert wurde (plus der noch nicht programmierte RAM-Puffer < 1 Page).
4. **Commit beim Schließen**: `payload_bytes`, `frame_count`, `commit_crc`, danach `closed = 0x00`. Fehlt der Commit, wird der Chunk beim Mount aus den Pages rekonstruiert.
5. **Lösch-Nachweis**: nach Sector-Erase wird der ganze Sektor gelesen (Blank-Check) und dann das Byte 63 (`erase_ok`) auf 0x00 programmiert. Nur Sektoren mit leerem Header **und** `erase_ok == 0x00` sind Pool. Alles andere ohne gültigen Header (auch „alles 0xFF“) wird vor Benutzung neu gelöscht. Damit gilt die AN500-Regel ohne separates Journal: Ein unterbrochenes Löschen hinterlässt nie einen gesetzten Marker.
6. **Ring-Regel**: freigegeben werden nur Sektoren in `SYNCED`/`DISCARDED` oder ohne gültigen Header. Aufnahmen werden vom ersten zum letzten Chunk markiert; beim Mount wird eine teilweise markierte Aufnahme vervollständigt.
7. **Vorlösch-Pool**: Löschen passiert im Leerlauf (`dlog_maintain`), nie im Audiopfad, solange der Pool reicht.

Verworfen: LittleFS/SPIFFS (Dateisystem-Overhead, Wear-Leveling/GC nicht deterministisch, kein Bedarf an Verzeichnissen); Doppel-Header pro Sektor (bringt nichts, weil der Header nur einmal beim Öffnen geschrieben wird und ein zerrissener Header den leeren Chunk ohnehin wertlos macht).

## 5. Echtzeit

16 kbps Opus = 2 000 B/s ≈ 8 Pages/s, ein Sektor alle ~1,95 s. Worst case pro Sektor: 16 × 3 ms + ggf. 400 ms Erase. Mit Pool fällt das Erase im Audiopfad weg; der RAM-Puffer der Pipeline sollte trotzdem ≥ 1 s (2 KB) abdecken, Empfehlung 4 KB, damit auch ein Inline-Erase bei leerem Pool (max. 400 ms) keine Drops erzeugt.

## 6. Annahmen und Restrisiken

- Ein Erase-Abbruch, der genau nur die Zustandsbytes eines synchronisierten Sektors zurückflippt und Header + CRC intakt lässt, würde eine alte Aufnahme wieder als „nicht synchronisiert“ zeigen. Folge wäre ein Duplikat, kein Verlust; die App erkennt es an `rec_id` + Zeit. Wahrscheinlichkeit sehr gering, weil Erase den ganzen Sektor gleichmäßig betrifft.
- Schwache Bits, die erst später kippen, werden beim Lesen durch die Page-CRC erkannt (`DLOG_ERR_CRC`), nicht repariert.
- Der W25Q128 ist nicht der Boot-Flash (der liegt im ESP32-C3-MINI-Modul), Erase blockiert also keinen Code.

## 7. Testorakel

| Orakel | Herkunft |
|---|---|
| Nach Stromausfall an **jeder** Programmier-/Löschoperation eines Szenarios mountet der Ring, jede gelistete Aufnahme ist ein **Präfix** der geschriebenen Frames (Inhalt bitgenau). | Abschnitt 4.3/4.4 |
| Verlust je Abbruch ≤ RAM-Puffer + 1 Page = 2 × 248 B + 1 Frame | Abschnitt 4.3 |
| Kein Sektor mit `CLOSED`, aber ohne `SYNCED`/`DISCARDED` wird je gelöscht | Ring-Regel 4.6 |
| Sektor mit falscher Header-CRC, Sektor „alles 0xFF ohne erase_ok“ und teilgelöschter Sektor landen nie im Pool, sondern werden neu gelöscht | Abschnitt 2, 4.5 |
| Kapazität pro Sektor 3 904 Nutzbytes (184 + 15 × 248) | Format |
| Mount über 4 096 Sektoren liefert dieselben Aufnahmen wie vor dem Reboot | Format |
