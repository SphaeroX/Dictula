# Task_29 – Hardware V2: Bauteilrecherche

> Wann lesen: bevor du Bauteile, Schaltplan, Layout oder Firmware-Unterstützung für die Hardware V2 festlegst. Anforderungen und Grobkonzept: `docs/hardware/v2/README.md`.

> **Nachtrag 2026-12-15, Entscheidungen des Nutzers (E1–E7):** Modul, RGB-LED auf der Front (beidseitige Standard-Bestückung), Akku 402025, SD-NAND 4 GB, 24 kbps, kein Machbarkeitstest. Verbindlicher Stand: `docs/hardware/v2/README.md`, Abschnitt „Entscheidungen“. Wo diese Datei davon abweicht (seitliche LED, Akku 402030, Economic-Bestückung), gilt die README.

Stand 2026-12-15. Vier parallele Recherchen (Prozessor, Mikrofone, Speicher, Energie/Bedienung) mit Datenblättern, ESP-IDF-Quellen und dem JLCPCB-Teilekatalog. **Kennzeichnung:** (V) = in Datenblatt oder Quelle nachgelesen, (U) = unverifiziert oder eigene Schätzung. Preise sind LCSC/JLCPCB-Stückpreise bei 10 Stück in USD, Lagerbestand ist eine Momentaufnahme vom 2026-12-15. **Vor der Bestellung alle LCSC-Nummern, Preise und Bestände live prüfen.** Alle ICs, Mikrofone und Mechanik-Teile sind bei JLCPCB „Extended“ (Rüstgebühr je Teiletyp, siehe Abschnitt 8).

## Ergebnis auf einen Blick

| Baugruppe | Empfehlung | LCSC | $ @10 | Alternative |
|---|---|---|---|---|
| Prozessor | **ESP32-C6-MINI-1-N4** (Modul, Antenne auf dem Modul) + 32,768-kHz-Quarz | C5736265, Quarz C97606 | 3,51 + 0,20 | ESP32-C3-MINI-1-H4X (C41349510), ESP32-S3 nur bei Bedarf an Hardware-PDM |
| Mikrofone | **2× Infineon IM73D122V01**, PDM, Bottom-Port, SNR 73 dB(A), IP57 | C5563886 | 2× 2,09 | Budget: Zilltek ZTS6872SE (C42372687, 68 dB, 0,90 $); Top-Port: Knowles SPK0641HT4H-1 (C5159510, 64,5 dB) |
| Speicher | **SD-NAND 4 GB** CS CSNP32GCR01-BOW (LGA-8, über SPI) + Lastschalter | C5440134 | ~3,5–4,7 (U) | SLC, robuster bei Stromausfall: MK MKDV4GIL-AST, 512 MB (C26159626) |
| Lader | **TI BQ25185DLHR**, linear mit Power-Path, Taster-Eingang, WSON 2,2 × 2 mm | C19725033 | 1,48 | BQ25180YBGR (I2C, Ship-Mode, nur als BGA → teurere Bestückung) |
| 3,3-V-Regler | **Richtek RT9080-33GJ5**, LDO 600 mA, Iq 2 µA | C841192 | 0,12 | TLV75533 (25 µA) |
| Akkumessung | Teiler 2 × 1 MΩ + 100 nF an SYS → ADC | Basic-Teile | < 0,01 | MAX17048 (nur bei Bedarf an genauen Prozent) |
| USB-C | SHOU HAN TYPE-C 16P CB0.8 (versenkt) + **USBLC6-2P6** (ESD) | C2906289, C15999 | 0,10 + 0,22 | Aufliegende Buchse C2765186 |
| Vibration | **KOTL Z3OC1T8219731**, SMD-Unwuchtmotor (ERM), reflowfähig; Treiber AO3400A + 1N5819WS | C2894731 | 1,23 | Flachmotor Ø 7 mm mit Litzen (C2895081, Handlötung) |
| RGB-LED | **XINGLIGHT XL-3210RGBC-YG**, seitlich abstrahlend, gemeinsame Anode | C965884 | 0,04 | XL-1615RGBC-RF (C965840, nach oben abstrahlend, nur bei Bestückung der Front) |
| Taster | **Panasonic EVPAKE31A**, seitlich betätigt, 1,6 mm hoch, IP67, 500 000 Zyklen | C569760 | 0,17 | Alps SKRTLAE010 (C110293) |
| Akku | LiPo **402030** (~200 mAh) mit Schutzplatine, Lötpads | – | ~2–4 (U) | 402025 (~150 mAh, kürzer), 502030 (~250 mAh, dicker) |

Teilesumme ohne Akku ≈ **16 $ je Gerät** bei 10 Stück (U, Summe der Momentaufnahmen).

## 1. Prozessor

**Wichtigster Befund: Nur der ESP32-S3 wandelt PDM in Hardware in PCM um.** ESP32-C3, C5, C6, C61 und H2 lesen PDM nur roh ein (eine Datenleitung, zwei Mikrofone als L/R); die Dezimierung muss in Software laufen (V, ESP-IDF `soc_caps.h` v5.5–v6.1 und I2S-Doku). Ein Dezimierer mit Nachschlagetabelle (8 Bit je Zugriff) kostet für zwei Mikrofone bei 768 kHz–1,024 MHz etwa 2–5 % CPU bei 160 MHz, ein naiver CIC-Filter 15–25 % (U). Mit Opus (v1 gemessen: ~38 % CPU) bleibt die Last bei ~40–45 %.

**Nachgeprüft im lokalen ESP-IDF v6.1.1** (`components/esp_driver_i2s/include/driver/i2s_pdm.h`, `components/esp_hal_i2s/i2s_hal.c`): Der C6 hat `SOC_I2S_SUPPORTS_PDM_RX` (Rohdaten) mit einer Datenleitung. `I2S_PDM_RX_SLOT_RAW_FMT_DEFAULT_CONFIG(…, I2S_SLOT_MODE_STEREO)` setzt `I2S_PDM_SLOT_BOTH`, und `i2s_hal_pdm_set_rx_slot` schaltet für Stereo beide Slots ein (16 Bit je Slot). Zwei Mikrofone an einer Leitung (L/R) sind damit eine offiziell vorgesehene Konfiguration; ein IDF-Beispiel dafür gibt es nicht. Die Taktangabe ist im Rohmodus die PDM-Bitrate („typically 1.024 MHz ~ 6.144 MHz“).

| | ESP32-C3 | **ESP32-C6** | ESP32-C5 | ESP32-S3 |
|---|---|---|---|---|
| PDM RX | nur roh | nur roh | nur roh | Hardware-PDM→PCM, bis 4 Leitungen |
| Aktiv 160 MHz (ohne Funk) | 23–28 mA (V) | 27–38 mA (V) | 26–37 mA (V) | 40–55 mA (V) |
| Light Sleep (Datenblatt) | 130 µA (V) | **35 µA** mit abgeschalteter Peripherie (V) | 60 µA (V) | 240 µA (V) |
| Light Sleep mit BLE, 32-kHz-Quarz | 140 µA (V) | **34 µA** (V) | – | 230 µA (V) |
| Deep Sleep | 5 µA (V) | 7 µA (V) | 12 µA (V) | 7–8 µA (V) |
| Weckfähige GPIOs (Deep Sleep) | 0–5 | 0–7 | 0–6 | 0–21 (V) |
| Modul (PCB-Antenne) | 13,2 × 16,6 × 2,4 mm | 13,2 × 16,6 × 2,4 mm | 15,4 × 21,3 mm | 15,4 × 20,5 mm (V) |
| Preis Modul / Bestand | 2,75 $ / 3 779 | 3,51 $ / 2 989 | nicht gelistet | 4,19 $ / 7 632 |
| Portierung von V1 | keine | gering, ~1–3 Tage (U) | gering, Chip-Revision im Umbruch | mittel, Xtensa (U) |

**Empfehlung: ESP32-C6-MINI-1-N4.** Gleicher RISC-V-Kern und dieselbe IDF wie V1, gleiche Modulgröße, 512 KB SRAM, 8 weckfähige Pins. Mit 32-kHz-Quarz sinkt der Light Sleep auf ~35 µA: Das Gerät kann dauerhaft im Light Sleep warten (sofortiges Aufwachen, Pre-Roll bleibt erhalten) und hält trotzdem Monate. Der Bewegungssensor (LSM6DSL) wird überflüssig, wenn der Taster auf einem weckfähigen Pin liegt.

- **Quarz ist wichtiger als der Chip:** Ohne 32,768-kHz-Quarz zieht BLE im Light Sleep auf jedem Chip 2,3–3,3 mA (V, IDF-Beispiel `nimble/power_save`). Das V1-Modul hat keinen.
- **Nackter Chip statt Modul** spart ~100 mm² und ~1,5 mm Bauhöhe, braucht aber 4 Lagen, ein abgestimmtes Anpassnetzwerk (Netzwerkanalysator) und eigene Antenne; der ESP32-C6FH4 ist aktuell nicht lieferbar (Bestand 0). Für die erste V2-Serie nicht empfohlen, siehe „Mini-Variante“ in `docs/hardware/v2/README.md`.
- **ESP32-S3** nur, wenn sich die Software-Dezimierung im Machbarkeitstest nicht bewährt: Hardware-PDM, ESP-SR (Rauschunterdrückung, Beamforming; auf C3/C5/C6 nicht verfügbar), aber 1,7-facher Aufnahmestrom, 230 µA Light Sleep, größeres Modul. Entrauschen ist auf dem Handy besser aufgehoben (Task_28).
- **nRF5340/nRF52840** (wie ReSpeaker Clip und Omi): Hardware-PDM und 1,5–3 µA Schlafstrom, aber kompletter HAL-Neubau auf Zephyr (2–6 Wochen, U), kein WLAN, kleine Module bei JLCPCB kaum verfügbar. Nicht empfohlen.

## 2. Mikrofone und Akustik

Alle bei JLCPCB lieferbaren PDM-Mikrofone mit ≥ 68 dB SNR haben einen **Bottom-Port** (Schallöffnung auf der Lötseite), alle lieferbaren Top-Port-Typen liegen bei ≤ 65 dB. Daraus folgt der Aufbau: **Bauteile auf der Akkuseite, Front glatt, Schallloch durch die Platine** (Smartphone-Bauweise). Das geht mit einseitiger Bestückung: In KiCad ist die Akkuseite F.Cu, die Gerätefront ist die blanke Unterseite.

| Teil (LCSC) | Port | Größe mm | SNR dB(A) | Empf. dBFS | Strom normal → Low-Power | Takt aus | $ @10 / Bestand |
|---|---|---|---|---|---|---|---|
| **IM73D122V01** (C5563886) | Bottom, IP57 | 4 × 3 × 1,2 | 73 @ 3,072 MHz, 71 @ 1,536, **69 @ 768 kHz** (8 kHz Bandbreite) | −26 ±1 | 980 → **280 µA @ 768 kHz** | 1 µA | 2,09 / 1 905 |
| IM72D128V01 (C5119248) | Bottom, IP57 | 4 × 3 × 1,2 | 72 / 67 @ 768 kHz | −36 ±1 | 980 → 280 µA | 1 µA | 2,39 / 5 060 |
| IM69D128SV01 (C6276231) | Bottom, IP57 | 3,5 × 2,65 × 0,98 | 69 / 66 @ 768 kHz | −37 ±1 | 520 → 180 µA | 1 µA | 2,30 / 530 |
| Zilltek ZTS6872SE (C42372687) | Bottom | 3,5 × 2,65 × 0,98 | 68 | −26 ±1 | 800 → 300 µA | 50 µA | 0,90 / 3 817 |
| Knowles SPK0641HT4H-1 (C5159510) | **Top** | 4 × 3 × 1,0 | 64,5 | −26 ±1 | 630 → 230 µA | 26 µA | 1,08 / 4 031 |
| MEMSensing MSM261DHP006 (C22390138) | **Top** | 4 × 3 × 1 | 64 | −26 ±1 | 670 → 290 µA | 1 µA | 0,55 / 1 396 |
| TDK T5838 (C7230692) | Bottom | 3,5 × 2,65 | 68 | −41 / −26 | 310 → 120 µA | 0,8 µA | 2,15 / **1**, braucht 1,8 V |

Alle Werte (V) aus den Datenblättern, Preise/Bestand aus dem JLCPCB-Katalog. V1 hatte ICS-43434 mit 65 dB.

**Empfehlung: 2× IM73D122V01.** 8,5 dB weniger Eigenrauschen als das beste Top-Port-Mikrofon, −26 dBFS (passt auch zu einem 16-Bit-Pfad), IP57, Toleranz ±1 dB / ±2° (beide von derselben Rolle, dann ist keine Kalibrierung nötig). Im Low-Power-Fenster 768 kHz: 280 µA je Mikrofon und 69 dB(A) über genau das Opus-Wideband (8 kHz). Taktfenster 0,45–0,85 / 1,2–1,65 / 2,0–2,6 / 2,9–3,3 MHz (V).

**Akustik-Regeln** (ST AN4427, Infineon AN557, TDK AN-1003, Knowles AN-21):

- Schallloch in der Platine 0,8 mm (4×3-mm-Typen), im Gehäuse 1,0–1,5 mm (U). Kanal kurz, weit und gleichmäßig, Länge < 2 × Durchmesser, keine Kammern. Bei 0,8 mm Platine + ~1,5 mm Dichtung/Wand liegt die Helmholtz-Resonanz weit über 8 kHz (ST AN4427: r 0,2 mm, 2 mm Länge → 20,6 kHz).
- **Geschlossener, weicher Dichtring** zwischen Platine und Frontdeckel, damit das Mikrofon nur außen hört (nicht Motor, Taster, Akku im Inneren). Den Lötring des Mikrofons vollständig verlöten.
- Netz/Membran im Kanal verändert den Frequenzgang; bei IP57-Typen reicht ein Staubnetz. Ports beim Zusammenbau abkleben, nie anblasen.
- **Zwei Mikrofone nebeneinander auf der Front** (Breitseite zum Sprecher): Mitteln bringt +3 dB nur gegen unkorreliertes Rauschen (Eigenrauschen, Wind). Ein Richtstrahl zum Sprecher ist mit dieser Anordnung nicht möglich (Sprecher liegt auf der Symmetrieachse). Echter Nutzen: Redundanz, falls ein Loch vom Finger verdeckt ist, und Wind-Erkennung durch Vergleich beider Kanäle. Abstand 15–25 mm, im oberen Drittel, wo keine Finger liegen (U).
- **Vibration nie während der Aufnahme:** Der ReSpeaker Clip wartet in der Firmware, bis sein Motor steht, bevor er die Mikrofone einschaltet (V, `audio.c`). Motor ans andere Ende, weich gelagert.
- Wind: Gehäusekanten mit ≥ 2 mm, besser 4 mm Radius; flache Mulde über den Ports hilft.

## 3. Speicher

Opus braucht 0,45 MB je kbps und Stunde: 16 kbps → 7,2 MB/h, 24 kbps → 10,8 MB/h, 32 kbps → 14,4 MB/h.

| Typ / Teil (LCSC) | Kapazität | $ (U) | Schnittstelle | Ruhestrom | Bemerkung |
|---|---|---|---|---|---|
| **SD-NAND CSNP32GCR01-BOW** (C5440134) | 32 Gbit = 4 GB | 3,4–4,7 @1 | SD 4-Bit + SPI | 150 µA typ / 200 µA max (V) | MLC (U), 0–70 °C (V), LGA-8 8 × 6,2 mm |
| SD-NAND MKDV4GIL-AST (C26159626) | 4 Gbit = 482 MB | 3,4–4,8 | SD + SPI | ≤ 130 µA (V) | **SLC, 100 k Zyklen, Stromausfall-Management** (V), −40…85 °C |
| SD-NAND CSNP4GCR01-AMW (C2691596) | 4 Gbit | 4,62, **Bestand 0** | SD + SPI | 200 µA (V) | SLC; in Omi verbaut |
| SPI-NAND W25N01GV (C88868) | 1 Gbit = 128 MB | ~1,1 | QSPI | 10 µA (V) | rohes NAND: eigene Fehlerblock-Verwaltung (Dhara), 2–4 Gbit teurer als 4 GB SD-NAND |
| SPI-NOR W25Q01JV (C6926235) | 128 MB | 4,6–6,8 | QSPI | ~1 µA | oft nicht lieferbar |
| eMMC FEMDRW008G (C3249966) | 8 GB | ~8 | nur SDMMC | – | BGA 11,5 × 13 mm, am C6 nicht nutzbar (kein SDMMC-Host) |

| Nutzbar | 16 kbps | 24 kbps | 32 kbps |
|---|---|---|---|
| 16 MB (V1) | 2,3 h | 1,5 h | 1,1 h |
| 482 MB (4 Gbit SLC) | 67 h | 45 h | 33 h |
| ~3,7 GB (32 Gbit, U) | ~514 h | ~343 h | **~257 h** |

**Empfehlung: SD-NAND auf einem LGA-8-Footprint (6 × 8 mm), Standard 4 GB (CSNP32GCR01-BOW).** Pro Gigabyte am günstigsten, 4 GB kosten etwa so viel wie 512 MB. Vorbilder: ReSpeaker Clip (2 GB SD über SPI, FAT32) und Omi (512 MB, CSNP4GCR01). Alle SD-NAND sprechen dasselbe SD-Protokoll; die Wahl kann bis zur Bestellung offen bleiben.

- **Lastschalter ist Pflicht:** 130–250 µA Ruhestrom wären 22–42 mAh pro Woche. P-FET AO3401A (C15127, **Basic**) mit Gate-RC für die Anstiegszeit (SD-NAND verlangt 0,1–35 ms Rampe und ≥ 1 ms unter 0,5 V vor dem Wiedereinschalten, V). Pull-ups von CMD/DAT am geschalteten Zweig; im ausgeschalteten Zustand CLK/CMD/DAT auf LOW oder hochohmig.
- **MLC-Risiko:** Bei MLC kann ein Stromausfall während des Schreibens früher geschriebene Seiten beschädigen (Paired Pages, linux-mtd). Beim Bring-up Stromausfall-Test fahren; schlägt er fehl, auf das SLC-Teil (512 MB) wechseln. Passung des 6,2-mm-Gehäuses auf das 6 × 8-Land-Pattern im Schaltplan-Task prüfen.
- **ESP-IDF:** Am C6 nur `sdspi_host` (max. 20 MHz, weit mehr als die nötigen ≤ 8 KB/s). Rohzugriff über `sdmmc_read_sectors`/`sdmmc_write_sectors`; nach `sdmmc_erase_sectors` im SPI-Modus Karte neu initialisieren (V).
- **Log-Format muss sich ändern** (Flash-Format 3): NOR-Bitlöschungen gehen auf SD-NAND nicht (512-B-Sektoren, FTL im Controller). Vorschlag: append-only Ring aus 64-KB-Segmenten mit Kopfsektor (Magic, Version, 64-Bit-Sequenz, Aufnahme-ID, CRC32); Audio in Schüben aus einem RAM-Puffer von ≥ 1–2 s schreiben (Garbage Collection kann Hunderte ms blockieren, U); Zustände (CLOSED/SYNCED/DISCARDED) als angehängte Journal-Einträge statt Bitlöschungen; beim Start Kopf per Binärsuche über die Sequenznummern finden, abgerissenes Ende per CRC verwerfen. Kein FAT (nicht stromausfallsicher, kostet RAM; Handy und CLI holen ohnehin über das Protokoll). Spezifikation und Testvektoren in C, Python und Dart (`AGENTS.md`).

## 4. Energie

| Funktion | Empfehlung | Begründung |
|---|---|---|
| Lader | **BQ25185DLHR** (C19725033, WSON-10 2,2 × 2 mm, 1,48 $) | Linear, 1 A, **Power-Path** (SYS 4,5 V geregelt, Lader terminiert trotz Systemlast), 4 µA am Akku, Taster-Eingang, 3–18 V Eingang (25 V fest) (V). Standalone über Widerstände, kein I2C. Ship-Mode und Verhalten des Taster-Eingangs im Schaltplan-Task am Datenblatt SLUSF65A prüfen (U). |
| Alternative Lader | BQ25180YBGR (C3682423, DSBGA-8 1,6 × 1,1 mm, 1,58 $) | I2C, Ship-Mode 15 nA, UVLO 2,0–3,0 V einstellbar (V). Aber: BGA braucht JLCPCB-Standardbestückung (Abschnitt 8), Ladestrom startet bei 10 mA, I2C-Watchdog setzt nach 160 s zurück (Firmware muss beides bei jedem Start setzen, V). |
| 3,3 V | **RT9080-33GJ5** (C841192, 0,12 $, Original Richtek) | 600 mA, Iq 2 µA, Dropout 0,31 V @ 600 mA (V). Ein Buck-Boost lohnt nicht: Unter ~3,4 V Zellspannung steckt nur wenig Kapazität, Spule und Schaltrauschen neben den Mikrofonen (U). |
| Akkumessung | 2 × 1 MΩ + 100 nF **an SYS** (nicht an BAT) | ~2 µA; im Ship-Mode/aus fließt nichts; beim Laden über Lader-Status statt Spannung. |
| Akkuschutz | Zelle **mit** Schutzplatine (PCM) bestellen | Dann kein DW01A auf der Platine. Brownout-Schwelle der Firmware (2,92 V) greift vor der PCM (~2,5 V, U). |
| ESD | USBLC6-2P6 (C15999, SOT-666 1,6 × 1,6 mm) | D+, D−, VBUS. Dazu 2 × 5,1 kΩ an CC1/CC2 (C25905, Basic). |

**Ruhestrom-Budget V2 (gerechnet, U):** ESP32-C6 Light Sleep ~35 µA + LDO 2 + Lader 4 + Teiler 2 + Mikrofone 2 × 1 + SD-NAND 0 (abgeschaltet) ≈ **45 µA → ~150 Tage** mit 200 mAh (85 % nutzbar). Im Deep Sleep (~7 µA Chip) ≈ 17 µA → über ein Jahr; dann dominiert die Selbstentladung. Zum Vergleich V1: ~215–248 µA, ~30 Tage.

**Aufnahme (U):** ESP32-C6 bei 160 MHz ~35–38 mA + Mikrofone 2 × 0,3 mA + SD-NAND im Mittel < 1 mA ≈ 40 mA → ~4 h am Stück mit 200 mAh.

## 5. Bedienung: Taster, Vibration, LED

**Taster: Panasonic EVPAKE31A** (C569760): seitlich betätigt, 3,9 × 2,9 × 1,6 mm, 1,6 N, 0,12 mm Hub, IP67, 500 000 Zyklen (V). Flachster der Kandidaten, klarer Druckpunkt. Im Gehäuse ein Stößel mit ~0,1 mm Vorspannung. An einen weckfähigen LP-GPIO (nicht an einen Strap-Pin wie GPIO9 in V1).

**Vibration: KOTL Z3OC1T8219731** (C2894731, 1,23 $, 20 597 Stück): SMD-Unwuchtmotor, 4 × 3 mm Querschnitt, ~11 mm lang (U), 2,7 V (2,3–3,2 V), ≤ 85 mA, reflowfähig (V). Einziger Vibrationsmotor, den JLCPCB ohne Handarbeit setzt. Treiber: AO3400A (C20917, Basic) Low-Side, 100 Ω Gate-Widerstand (C25076) + 100 kΩ Pulldown (C25741), Freilaufdiode 1N5819WS (C191023, Basic), Motor an SYS, PWM ~20–25 kHz mit Tastgrad 2,7 V / V_SYS. Anlaufzeit ERM ~30–80 ms (U). Unwucht muss über die Platinenkante oder über einen Ausschnitt ragen. Knackigeres Gefühl: LRA (C2682305) + DRV2605L (C527464), ~+2 $ und ein IC mehr.

**RGB-LED:** Adressierbare LEDs (WS2812, SK6805) ziehen auch aus 0,35–0,6 mA, das leert 200 mAh in 2–3 Wochen, und brauchen meist ≥ 3,7 V (V). Deshalb eine einfache RGB-LED mit gemeinsamer Anode an 3,3 V und drei Kathoden-Widerständen an LEDC-PWM-Pins (2–3 mA je Farbe; Startwerte rot 470 Ω, grün 330 Ω, blau 200 Ω, Farbabgleich per PWM).

Weil die Bauteile auf der Akkuseite sitzen, sieht man eine nach oben abstrahlende LED von vorne nicht, und eine RGB-LED zur Rückwärtsmontage (durch ein Loch in der Platine) gibt es bei JLCPCB nicht (nur einfarbige 1206-Typen, z. B. XL-3216SURC-FB C3646938). Lösungen:

1. **Empfohlen: seitlich abstrahlende RGB-LED XL-3210RGBC-YG** (C965884, 3,2 × 1,5 × 1,0 mm, gemeinsame Anode, 0,04 $, 165 805 Stück) an der Platinenkante. Das Licht tritt durch ein Fenster bzw. einen Lichtleiter in der Gehäusekante aus und ist von vorne und von der Seite sichtbar. Einseitige Bestückung, echte Farbmischung.
2. Eine RGB-LED (XL-1615RGBC-RF, C965840) auf der Front: braucht beidseitige Bestückung (Standard-Bestückung, ~+57 $ je Auftrag, Abschnitt 8) oder Handlötung.
3. Drei einfarbige Rückwärts-LEDs (R, G, B, je 1206) über drei Löchern hinter einem Diffusor: einseitig, aber drei Lichtpunkte, schwache Mischung bei dünnem Deckel.

## 6. USB-C

SHOU HAN TYPE-C 16P CB0.8 (C2906289, 0,10 $): in einer Kantenaussparung um 0,8 mm versenkt; bei 0,8-mm-Platine schließt der Körper bündig mit der Front ab und steht ~2,4 mm auf der Bauteilseite (U, Zeichnung prüfen, ebenso ob die Schirmbeine THT sind). Rückfall: aufliegende Buchse C2765186 (~3,2 mm hoch). VBUS-Überspannung fängt auch der Lader ab (25 V fest).

## 7. Akku

Bezeichnung = Dicke × Breite × Länge in 0,1 mm/mm (402030 = 4,0 × 20 × 30 mm).

| Format | Kapazität typ. (U) |
|---|---|
| 302030 | ~140 mAh |
| 402025 | ~150 mAh |
| **402030** | 185–210 mAh |
| 502030 | 240–250 mAh |
| 402535 | 300–320 mAh |

Zelle mit Schutzplatine (PCM, meist am Ableiterende gefaltet, oft in der Länge enthalten; beim Händler prüfen). Anschluss über **Lötpads mit großer +/−-Markierung**; JST-SH 1,0 mm (C160402) nur für Entwicklungsmuster, weil die Polung bei Akkuhändlern nicht einheitlich ist.

## 8. JLCPCB-Fertigung

| | Economic PCBA | Standard PCBA |
|---|---|---|
| Seiten | **nur einseitig** (V, Fähigkeitstabelle) | ein- und beidseitig |
| Mindestgröße | Platine 10 × 10 mm | **70 × 70 mm**, kleine Platinen also im Nutzen mit Rändern und Passermarken |
| Einrichtung + Schablone | **8,18 $ + 1,53 $** | 25,56 $ + 8,21 $ (einseitig), 51,12 $ + 16,42 $ (beidseitig) |
| Rüstgebühr | 3,07 $ je Extended-Teiletyp | 1,53 $ je Teiletyp |
| Feinste Bauteile | 0402, IC-Raster 0,4 mm, BGA ≥ 0,5 mm | 0201/01005, 0,35 mm, BGA 0,3–0,35 mm |
| Lagen, Dicke | 2/4/6 Lagen, 0,8–1,6 mm | – |

Stand der Gebühren: JLCPCB-Hilfeartikel vom 22.10.2026 (V); zusätzlich 0,0016 $ je Lötstelle.

- **Folgerung:** Mit Bauteilen nur auf der Akkuseite, WSON-Lader und Modul reicht die **Economic-Bestückung**. (Entscheidung E4: RGB-LED auf der Front → beidseitig → **Standard-Bestückung**.) Bei ~12 Extended-Typen kostet ein Auftrag ~10 $ Einrichtung + ~37 $ Rüstgebühren + Platinen und Lötstellen (U).
- Leiterplatte: FR4 0,8 mm ist Standard. Platinen ≤ 30 mm Kantenlänge kosten Aufpreis; Nutzen mit Mausbissen (Economic) ist möglich. Leiterbahn/Abstand 0,10/0,10 mm (2 Lagen), Via 0,15/0,25 mm (V).
- 0,4-mm-QFN liegt bei Economic genau an der Grenze; das Modul hat gröbere Pads. WLCSP ist nicht ausdrücklich gelistet.

## 9. Referenzgeräte

- **Seeed reSpeaker Clip** („Open Wearable AI Recorder“, 75,90 $ ohne MwSt.): nRF5340 + nRF7002 (WLAN 6), PMIC nPM1300, **2 PDM-Mikrofone an 1,8 V** über Pegelwandler, Takt 1,28 MHz, 16 kHz stereo → mono **Opus 32 kbps**; **2 GB Speicher im SD-Format über SPI (FAT32)**, vermutlich ein gelötetes SD-NAND (U); 8 MB NOR; 240 mAh, 18 h Aufnahme; 35 × 35 mm, OLED, Vibrationsmotor. Firmware und App offen, STEP-Modell öffentlich, **kein Schaltplan** (V, Seeed-Wiki, GitHub `Seeed-Studio/reSpeaker_Clip`). Mikrofontyp nicht genannt, vermutlich TDK T5838 (U).
- **Omi:** nRF5340 + nRF7002, 2× T5838, 512 MB SD-NAND (CSNP4GCR01-DPW), LSM6DS3TR-C; Hardware komplett offen (Schaltpläne, Gerber) (V, docs.omi.me).
- **Plaud NotePin:** 2 MEMS-Mikrofone, 64 GB, 270 mAh; Bauteile unbekannt, geschlossen.

Dictula V2 liegt damit bei Speicher (4 GB) und Mikrofon-SNR (73 dB) auf oder über dem Niveau der Referenzen, bei kleinerem Volumen als der Clip.

## 10. Folgen für die Firmware

1. **Zweites Ziel `esp32c6`** und Board-Auswahl (Kconfig), Pins je Board in `dictula_hal`. Der Kern `dictula_core` bleibt plattformfrei.
2. **PDM-Dezimierer** (Software, im Kern, host-testbar mit Vektoren): 2 Kanäle roh → 16 kHz PCM; Taktwahl 768 kHz (Low-Power) oder 1,536 MHz.
3. **Speicher-Backend SD-NAND** mit neuem Log-Format (Flash-Format 3), Lastschalter-Steuerung, Schreibpuffer.
4. **RGB- und Vibrationsmuster** (Erweiterung von `led_pattern`, neues Haptik-Muster), Vibration nie bei laufenden Mikrofonen.
5. **Energie:** Akkuspannung messen (ersetzt das reine Akkumodell), Lader-Status, Light Sleep mit 32-kHz-Quarz als Standard, Taster-Wake aus Deep Sleep; der IMU-Pfad entfällt auf V2.
6. **Protokoll:** Hardware-Version in `HELLO`/`STATUS`, damit App und CLI beide Platinen unterscheiden.

## 11. Risiken – vor dem Layout prüfen

| Nr | Risiko | Prüfung |
|---|---|---|
| K1 | Rohes Stereo-PDM auf einer Leitung am C6: offiziell im IDF vorgesehen, aber an unserer Hardware ungeprüft | Machbarkeitstest auf DevKit **vom Nutzer abgelehnt (E6)** → Prüfung im Bring-up; auf der Platine Testpads an PDM-Takt/-Daten und Option (0 Ω, unbestückt) für eine getrennte Datenleitung von Mikrofon 2; Mono mit einem Mikrofon geht immer |
| K2 | MLC-SD-NAND und Stromausfall | Stromausfall-Test im Bring-up; Rückfall SLC (512 MB) |
| K3 | Antenne: Akku hinter der Platine, Hand und Hosentasche verstimmen | Antennenende des Moduls über den Akku hinaus legen, keine Metallteile davor; RSSI-Messung im Bring-up |
| K4 | Lieferbarkeit: alle Kernteile Extended, Bestände schwanken (C6-Modul 2 989, IM73D122 1 905) | Vor Bestellung live prüfen; Alternativen stehen oben |
| K5 | BQ25185: Ship-Mode und Taster-Eingang nicht verifiziert | Datenblatt SLUSF65A im Schaltplan-Task |
| K6 | USB-C CB0.8: Höhe und Schirmbeine nicht verifiziert | Zeichnung im Schaltplan-Task |
| K7 | Motor koppelt in die Mikrofone | Motor am anderen Ende, weich gelagert; Firmware sperrt Vibration bei Aufnahme |

## Quellen

**Prozessor:** ESP-IDF `soc_caps.h` (release/v6.1, z. B. https://raw.githubusercontent.com/espressif/esp-idf/release/v6.1/components/soc/esp32c3/include/soc/soc_caps.h); I2S-Doku https://docs.espressif.com/projects/esp-idf/en/latest/esp32c3/api-reference/peripherals/i2s.html; Datenblätter ESP32-C3 v2.5, ESP32-C6 v1.6, ESP32-C5 v1.5, ESP32-S3 v2.2 (espressif.com); https://github.com/espressif/esp-idf/blob/release/v6.1/examples/bluetooth/nimble/power_save/README.md; https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c3/pcb-layout-design.html; https://github.com/espressif/esp-sr; https://jlcpcb.com/partdetail/ESP32-C3-MINI-1-H4X/C41349510

**Mikrofone:** Datenblätter IM73D122, IM72D128, IM69D128S, IM69D130 (infineon.com), ZTS6872SE, SPK0641HT4H-1, MSM261DHP006 (LCSC), T5838 (über jlcpcb.com/partdetail); ST AN4427 https://www.st.com/resource/en/application_note/dm00103201-gasket-design-for-optimal-acoustic-performance-in-mems-microphones-stmicroelectronics.pdf; Infineon AN557 https://www.mouser.com/pdfDocs/Infineon-AN557_MEMS_microphone_mechanical_and_acoustical_implementation-AN-v01_01-EN.pdf; TDK AN-1003 https://invensense.tdk.com/?p=6984; Knowles AN-21 https://www.knowles.com/docs/default-source/default-document-library/an-21-microphone-wind-noise.pdf

**Speicher:** https://www.lcsc.com/product-detail/C5440134.html, C26159626, C2691596, C88868; Datenblätter CSNP32GCR01-BOW, MK MKDVxGIL-AST, XTX XTSD0xG, W25N01GV; https://docs.espressif.com/projects/esp-idf/en/latest/esp32c6/api-reference/peripherals/sdspi_host.html; https://docs.espressif.com/projects/esp-idf/en/latest/esp32c6/api-reference/storage/sdmmc.html; https://components.espressif.com/components/espressif/spi_nand_flash; https://lists.infradead.org/pipermail/linux-mtd/2015-March/058433.html

**Energie und Bedienung:** https://www.ti.com/lit/ds/symlink/bq25180.pdf; https://www.ti.com/product/BQ25185 (Datenblatt SLUSF65A); https://www.richtek.com/Products/Linear%20Regulators/Single%20Output%20Linear%20Regulator/RT9080; https://www.lcsc.com/datasheet/C2894731.pdf (Motor); https://www.lcsc.com/datasheet/C965840.pdf (LED); https://industry.panasonic.com/global/en/products/control/switch/light-touch/number/evpake31a; JLCPCB-Katalogspiegel https://jlcsearch.tscircuit.com/components/list.json?search=<Teil>

**JLCPCB:** https://jlcpcb.com/capabilities/pcb-assembly-capabilities; https://jlcpcb.com/help/article/pcb-assembly-price; https://jlcpcb.com/capabilities/pcb-capabilities

**Referenzgeräte:** https://www.seeedstudio.com/respeaker-clip-wearable-ai-recorder.html; https://wiki.seeedstudio.com/respeaker_clip/; https://github.com/Seeed-Studio/reSpeaker_Clip; https://docs.omi.me/doc/hardware/consumer/electronics
