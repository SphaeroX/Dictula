# Research Task_07: Opus auf dem ESP32-C3, Ogg-Verpackung, IMA-ADPCM

> Wann lesen: bevor du Codec, Encoder-Einstellungen, die Ogg-Verpackung (App/CLI) oder den ADPCM-Fallback änderst.

## 1. Opus-Implementierungen für ESP-IDF

| Variante | Einbindung | Lizenz | Kennzahlen | Bewertung |
|---|---|---|---|---|
| `espressif/esp_audio_codec` 2.6.x | `idf_component.yml`: `espressif/esp_audio_codec: "^2.6.2"` | Espressif-MIT (nur auf Espressif-Chips), vorkompiliert | nur S3 veröffentlicht: 48 kHz stereo 90 kbps cx0 24,9 % CPU, 29 KB Heap, ~40 KB Stack | Fallback-Kandidat; Bitratenbereich laut README ab 20 kbps (16 kbps prüfen) |
| `esphome/micro-opus` 0.4.1 | `esphome/micro-opus: "^0.4.1"` | Apache-2.0 + BSD (libopus) | S3 @ 240 MHz, fixed point, 16 kHz mono VOIP 16 kbps: cx0 **3,9× Echtzeit**, cx2 2,9×; State 30–50 KB; Pseudostack 60–240 KB oder alloca mit 40–60 KB Task-Stack | **gewählt**: Quelltext, Fixed-Point, offene Lizenz |
| libopus 1.5.x selbst als Komponente | `FIXED_POINT`, `DISABLE_FLOAT_API`, `OPUS_BUILD`, genau eines von `VAR_ARRAYS`/`USE_ALLOCA`/`NONTHREADSAFE_PSEUDOSTACK` | BSD | wie micro-opus | gleicher Code, mehr Bauaufwand |

Quellen: [esp_audio_codec](https://components.espressif.com/components/espressif/esp_audio_codec), [README](https://github.com/espressif/esp-adf-libs/blob/master/esp_audio_codec/README.md), [micro-opus README](https://components.espressif.com/components/esphome/micro-opus/versions/0.4.1/readme), [micro-opus Benchmark](https://components.espressif.com/components/esphome/micro-opus/versions/0.4.1/examples/encode_benchmark), [libopus stack_alloc.h](https://raw.githubusercontent.com/xiph/opus/v1.5.2/celt/stack_alloc.h).

**Abschätzung C3:** 160 MHz RV32IMC ohne DSP-Erweiterungen statt 240 MHz Xtensa mit Erweiterungen → grob 3,9 × 160/240 × (0,6 … 0,9) ≈ 1,5 … 2,3× Echtzeit bei Complexity 0. Das liegt am Gate 1,5 und **muss am Gerät gemessen werden** (Akzeptanzkriterium). Für ESP32-C3 sind keine Messwerte veröffentlicht.

## 2. Encoder-Einstellungen

`OPUS_APPLICATION_VOIP`, `OPUS_SET_BITRATE(16000)`, `OPUS_SET_COMPLEXITY(0)`, `OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE)`, `OPUS_SET_MAX_BANDWIDTH(OPUS_BANDWIDTH_WIDEBAND)`, VBR an (Datei-Speicherung, kein fester Kanal), FEC aus, DTX aus (DTX spart Flash in Pausen, verkompliziert aber Granule-Positionen; später möglich). Bei 16-kHz-Eingang und Sprachsignal wählt libopus 1.5.2 **SILK-only**; Frames < 10 ms und `RESTRICTED_LOWDELAY` würden CELT erzwingen ([opus_encoder.c 1.5.2](https://raw.githubusercontent.com/xiph/opus/v1.5.2/src/opus_encoder.c), [CTL-Doku](https://opus-codec.org/docs/opus_api-1.5/group__opus__encoderctls.html)). Frame 20 ms = 320 Samples → bei 16 kbps im Mittel 40 B pro Frame.

## 3. Verlustfreie Ogg-Opus-Verpackung (für App/CLI, RFC 7845)

Das Gerät speichert nur rohe Opus-Pakete als `[len16][payload]` (Flash-Format). App bzw. CLI verpacken beim Export:

- **Ogg-Page** ([RFC 3533](https://www.rfc-editor.org/rfc/rfc3533.txt), [framing](https://xiph.org/ogg/doc/framing.html)): `OggS`, Version 0, Header-Typ (0x01 Fortsetzung, 0x02 BOS, 0x04 EOS), Granule u64, Serial u32, Seite u32, CRC u32, Segmentanzahl, Lacing-Werte (255 = Paket geht weiter). CRC: Polynom 0x04C11DB7, Init 0, **nicht reflektiert**, kein Final-XOR, über die Seite mit CRC-Feld = 0 (nicht zlib-CRC).
- **OpusHead** (19 B, eigene erste Seite mit BOS, Granule 0): `OpusHead`, Version 1, Kanäle 1, Pre-Skip u16, Eingangsrate u32 = 16000, Gain s16 = 0, Mapping-Familie 0. **OpusTags** auf Seite 2 (Granule 0).
- **Granule** zählt immer in 48-kHz-Samples: +960 pro 20-ms-Paket. **Pre-Skip** = `OPUS_GET_LOOKAHEAD` × 3; bei 16 kHz in libopus 1.5.2 Fs/400 + Fs/250 = 104 → **312**. Der Wert wird am Gerät per CTL gelesen und mit der Aufnahme übertragen.

([RFC 7845](https://www.rfc-editor.org/rfc/rfc7845.txt))

## 4. IMA-ADPCM (Fallback)

Algorithmus nach IMA Recommended Practices / Intel-DVI-Referenz: Index-Tabelle `-1,-1,-1,-1,2,4,6,8` (×2), Schrittweiten-Tabelle mit 89 Einträgen 7 … 32767. Kodieren: `diff = x − pred`, Vorzeichenbit 8, dann Bits 4/2/1 gegen `step`, `step/2`, `step/4`, `vpdiff` startet bei `step/8`, Prädiktor um `vpdiff` nachführen und auf int16 begrenzen, Index um Tabellenwert verschieben und auf 0 … 88 begrenzen. Speicherung im Ring als Frames zu 20 ms: Header (Prädiktor s16, Index u8, 0), danach 320 Codes à 4 Bit, low nibble zuerst (wie WAV-Format 0x0011) → 164 B/Frame = 65,6 kbps (~33 min auf 16 MB).

Quellen: [Microsoft IMA ADPCM](https://wiki.multimedia.cx/index.php/Microsoft_IMA_ADPCM), IMA Recommended Practices 3.0.

## 5. Gewählter Ansatz

- Opus über `esphome/micro-opus`, Complexity 0, Einstellungen aus Abschnitt 2. Encoder läuft in einem eigenen Task mit großem Stack (alloca-Modus) bzw. kleinem Pseudostack – am Gerät nach Stack-High-Water-Mark entscheiden.
- Gate: Echtzeitfaktor ≥ 1,5 am Gerät → Opus Default; sonst ADPCM Default (Codec-ID 1 im Sektor-Header).
- ADPCM als eigenes Kernmodul `dictula_core/adpcm`, bit-exakt gegen die Referenz getestet.

## 6. Testorakel

| Orakel | Herkunft |
|---|---|
| ADPCM-Codes und Endzustand bit-exakt gleich `audioop.lin2adpcm` (Python 3.12, Intel/DVI-Referenzimplementierung) für ein festes Testsignal | `tests/vectors/audio/ima_adpcm_ref.json`, erzeugt mit `tools/scripts/gen_adpcm_vectors.py` |
| ADPCM: Dekodieren der eigenen Codes ergibt exakt die vom Encoder mitgeführten Prädiktorwerte | Algorithmus-Definition |
| Ogg-CRC von `OggS`-Seiten: gegen bekannte Seite aus einer libopus/ffmpeg-Datei (Task_13/CLI-Export) | RFC 3533 |
| Opus-Pakete aus dem Ring kommen vollständig und in Reihenfolge zurück | Flash-Format |
