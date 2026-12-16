# PDM-Dezimierung in Software (Task_35)

> Wann lesen: bevor du `dictula_core/pdm_decim`, `tools/scripts/gen_pdm_filters.py` oder `hal_mic` für Hardware V2 anfasst.

Kennzeichnung wie in den anderen Research-Dateien: **(V)** verifiziert (Quelle/Messung), **(U)** unverifiziert/geschätzt.

## 1. Ausgangslage

- Hardware V2: zwei Infineon IM73D122V01 an einer gemeinsamen Datenleitung (GPIO7), Takt GPIO6. MK1 liegt mit L/R = GND, MK2 mit L/R = VDD; jedes Mikrofon treibt die Leitung in einer Takthälfte (V, Datenblatt, Schaltplan Task_32).
- Der ESP32-C6 liest PDM nur **roh** (kein PDM→PCM in Hardware) (V, ESP-IDF v6.1.1 `soc_caps.h`, Task_29). `I2S_PDM_RX_SLOT_RAW_FMT_DEFAULT_CONFIG(16-Bit, STEREO)` liefert abwechselnd ein 16-Bit-Wort je Slot; ein Wort enthält 16 aufeinanderfolgende PDM-Bits **eines** Mikrofons (V, `i2s_pdm.h`, `i2s_hal_pdm_set_rx_slot`).
- Ziel: 16 kHz, 2 Kanäle, im selben Format wie das I2S-Mikrofon von V1 (`int32` je Kanal, 24 Bit linksbündig), damit `audio_dsp` (L+R, Hochpass 100 Hz, Verstärkung, Limiter), Rekorder und Opus unverändert bleiben.

## 2. Taktwahl

| PDM-Takt | Dezimierung bis 16 kHz | Strom je Mikrofon | SNR (A, 8 kHz) | Bewertung |
|---|---|---|---|---|
| **768 kHz** | 48 | 280 µA (Low-Power) | 69 dB | **Standard**: 1,4 mA weniger für zwei Mikrofone, Wideband-Opus braucht nur 8 kHz Bandbreite |
| 1,536 MHz | 96 | 980 µA | 71 dB | Alternative, falls 768 kHz am C6 nicht sauber läuft (Taktfenster 1,2–1,65 MHz) |

Werte aus dem Datenblatt IM73D122 (V). Ob der C6 im Rohmodus 768 kHz sauber erzeugt, ist ungeprüft (U, die IDF-Doku nennt „typisch 1,024–6,144 MHz“); die Firmware stellt den Takt per Konstante um, der Dezimierer kann beide Faktoren.

## 3. Verfahren

**CIC gegen FIR mit Nachschlagetabelle.** Ein CIC-Filter 4. Ordnung braucht je Eingangsbit und Kanal vier Additionen im Takt der Bitrate (768 kHz × 2 × 4 = 6 M Additionen/s plus Kammstufen und anschließender FIR-Kompensation) (U, ≈ 15–25 % CPU). Ein FIR auf dem Bitstrom lässt sich byteweise mit Tabellen rechnen: Für jede der N/8 Bytepositionen im Filterfenster gibt es eine Tabelle mit 256 Einträgen = Summe ±h[k] über die 8 Bits. Ein Ausgangswert kostet N/8 Tabellenzugriffe, unabhängig von der Koeffizientenauflösung (V, Standardverfahren, z. B. OpenPDMFilter von ST, „PDM to PCM with LUT“).

**Gewählt: zweistufig.**

1. **Stufe 1, FIR 128 Taps auf dem Bitstrom, Dezimierung 16** (768 kHz → 48 kHz bzw. 1,536 MHz → 96 kHz). 16 Tabellen × 256 × `int32` = 16 KB Flash (`const`). Je Ausgang und Kanal 16 Zugriffe. Entwurf: Kaiser-Fenster, Durchlass bis 8 kHz, Sperrbereich ab 40 kHz (erstes Spiegelband um 48 kHz), ≥ 80 dB (U, gerechnet mit der Kaiser-Formel; geprüft im Test).
2. **Stufe 2, FIR 96 Taps polyphas, Dezimierung 3 bzw. 6** (48/96 kHz → 16 kHz), Koeffizienten Q15, Akkumulator 64 Bit. Durchlass bis 6,5 kHz (±0,5 dB), Sperrbereich ab 9 kHz ≥ 70 dB. Was zwischen 8 und 9 kHz liegt, spiegelt nach 7–8 kHz; dort hat Sprache kaum Energie, und Opus-Wideband begrenzt ohnehin bei ~8 kHz.

DC entfernt bereits der 100-Hz-Hochpass in `audio_dsp`; der Dezimierer braucht keinen eigenen.

**Rechenaufwand bei 768 kHz (U, im Gerät messen):**

| Stufe | Operationen/s (2 Kanäle) | ≈ Zyklen bei 160 MHz |
|---|---|---|
| 1 | 48 000 × 2 × 16 Tabellenzugriffe = 1,5 M | ~6–9 M (4–6 %) |
| 2 | 16 000 × 2 × 96 MAC = 3,1 M | ~6–9 M (4–6 %) |

Zusammen ~8–12 % CPU, mit Opus 24 kbps (V1: ~38 % bei 16 kbps, 24 kbps etwas mehr) unter der Zielmarke 60 %. Bei 1,536 MHz verdoppelt sich Stufe 1.

**Speicher:** Stufe 1 braucht ein Fenster von 16 Bytes je Kanal, Stufe 2 einen Ringpuffer von 96 Werten je Kanal.

**Skalierung:** Die Summe der Stufe-1-Koeffizienten ist so normiert, dass ein Dauer-1-Strom (+1) den Wert +2²³ ergibt; Stufe 2 hat Gleichverstärkung 1 und schiebt das Ergebnis um 8 Bit nach links (24 Bit linksbündig in `int32`, wie I2S von V1). Ein Sinus mit der Dichte 0,5 ± a/2 ergibt damit dieselben dBFS wie ein I2S-Mikrofon gleicher Empfindlichkeit (beide −26 dBFS bei 94 dB SPL), also passt die Verstärkung von V1 (`AUDIO_GAIN_DEFAULT_Q8`).

## 4. Rohformat und Bitreihenfolge

- Wortreihenfolge: Slot 0, Slot 1, Slot 0, … (Stereo, `I2S_PDM_SLOT_BOTH`). Welcher Slot zu welcher Taktflanke (also zu MK1 oder MK2) gehört, ist im IDF nicht dokumentiert (U) → im Bring-up prüfen (Finger auf ein Mikrofon). Für die Mischung L+R ist das gleichgültig.
- Bitreihenfolge im Wort: Annahme **MSB = ältestes Bit** (U). Der Dezimierer hat einen Schalter `lsb_first`; eine falsche Reihenfolge erkennt man sofort an verzerrtem Klang (16-Bit-Blöcke zeitlich gespiegelt). Bring-up-Punkt in Task_37.
- Bit 1 = +1, Bit 0 = −1 (Datenblatt: Dichte der Einsen ~ Schalldruck) (V).

## 5. Testorakel (Host, Unity)

Ein Sigma-Delta-Modulator 2. Ordnung im Test erzeugt aus einem Sinus den Bitstrom (Referenz: Schreier/Temes, „Understanding Delta-Sigma Data Converters“, Kap. 4), zwei Kanäle verschachtelt und in 16-Bit-Wörter gepackt wie der C6. Prüfungen:

| Prüfung | Erwartung |
|---|---|
| Sinus 1 kHz, −6 dBFS, 768 kHz | SNR ≥ 60 dB (Least-Squares-Fit bekannter Frequenz, Rest = Rauschen + Verzerrung); Pegel −6 dBFS ± 0,5 dB |
| Frequenzgang | 300 Hz, 1 kHz, 3 kHz, 6 kHz innerhalb ± 0,5 dB |
| Sperrbereich | Ton bei 10 kHz und 44 kHz (Spiegel nahe 48 kHz) ≥ 60 dB gedämpft |
| Kanaltrennung | Sinus nur links, rechts Stille (Muster 0101…) → rechts ≥ 70 dB unter links |
| Blockgrenzen | Ergebnis unabhängig von der Blockgröße der Aufrufe |
| 1,536 MHz | SNR ≥ 60 dB mit Dezimierung 96 |
| `lsb_first` | gespiegelter Strom mit Schalter ergibt dasselbe wie normal |

Die Schwellen liegen unter der Theorie (2. Ordnung, OSR 48: ≈ 79 dB SQNR über 0–8 kHz), damit der Test nicht am Modulator scheitert.

**Ergebnis (Host, `tests/firmware/test_pdm_decim.c`):** 1 kHz bei −6 dBFS: Pegel −6,02 dBFS, SNR 64,3 dB (768 kHz) bzw. 80,1 dB (1,536 MHz); 300 Hz / 3 kHz / 6 kHz: 64,9 / 67,1 / 67,8 dB, Pegel auf 0,01 dB genau; 10 kHz und 44 kHz verschwinden im Rauschboden (−75 dBFS). Gegenprobe: mit falscher Bitreihenfolge fällt der SNR auf 24 dB, der Test schlägt an. Der rechte Kanal mit Eingang 0 bleibt exakt konstant (Ruhemuster 0101…), Übersprechen entsteht also nur durch Fehler im Code. Die Koeffizienten-Tabelle ist erzeugt (`tools/scripts/gen_pdm_filters.py`, geprüft von `tests/tools/test_pdm_filters.py`); Stufe 1 ≤ −76 dB ab 39 kHz, Stufe 2 −71,5 dB bei 9 kHz.

## 6. Quellen

- ESP-IDF v6.1.1: `components/esp_driver_i2s/include/driver/i2s_pdm.h`, `components/esp_hal_i2s/i2s_hal.c`, `components/soc/esp32c6/include/soc/soc_caps.h` (lokal, Task_29).
- Infineon IM73D122V01 Datenblatt v1.0 (Taktfenster, Low-Power-Modus, SNR, Empfindlichkeit).
- ST UM2372 / OpenPDMFilter (Tabellenverfahren für PDM→PCM).
- R. Schreier, G. Temes: Understanding Delta-Sigma Data Converters, Wiley 2005 (Modulator 2. Ordnung, SQNR-Formel).
- J. F. Kaiser: Nonrecursive digital filter design using the I0-sinh window function, 1974 (Kaiser-Fenster, Längenformel).
