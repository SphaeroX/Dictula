<div align="center">

<img src="docs/hardware/v2/kicad/render/platine_3d.png" alt="Dictula V2 PCB render: ESP32-C6 module, two PDM microphones, USB-C" width="560">

# Dictula

**A pocket voice recorder that turns spoken thoughts into sorted, actionable notes, with speech recognition and AI running on your phone.**

ESP32-C6 firmware in C · Flutter Android app · on-device ASR + LLM · Cloudflare R2 · Claude routine

</div>

---

Hold the button for a second and talk. Let go and the recording is saved, Opus-compressed, on 4 GB of SD-NAND, and a short vibration confirms it. The next time your phone is nearby, the Android app pulls the recordings over Bluetooth LE. It transcribes them **locally** with a speech model, and a **local** language model gives each note a title and files it into one of your folders. Then the app uploads audio and transcript to your own Cloudflare R2 bucket, where a scheduled Claude routine writes summaries, to-dos and appointments.

No audio leaves the phone for transcription, and the device itself needs no Wi-Fi, account or cloud service.

> **Hardware V2 is designed but not built yet.** Schematic, layout, manufacturing files, enclosure and firmware support are done; the boards still have to be ordered and brought up. All pictures of V2 are renders, and all V2 battery figures are calculated. The first board (V1, ESP32-C3) is built and in daily use; the firmware supports both. See [Hardware V1](#hardware-v1) below.

## Highlights

- **Push-to-talk:** hold 1 s to record (0.5 to 2 s, configurable), with a pre-roll buffer so the first word isn't cut off. Clips under 1 s are discarded.
- **Pocket-sized:** about 25 × 36 × 11 mm, roughly half the volume of V1. Two PDM microphones face forward, the button sits on the side under your thumb.
- **Months of standby** on a 150 mAh cell: deep sleep with button wake about 10 months, light sleep with instant wake about 4 months (calculated).
- **About 340 hours** of speech on 4 GB SD-NAND: Opus at 24 kbps (16/32 selectable), 16 kHz mono, both microphones mixed. If power fails mid-recording, the log ring recovers every complete block already written.
- **Feedback without looking:** a vibration motor confirms saved, discarded and error states after you let go (never while the microphones run), and one RGB LED on the front shows status. The battery voltage is measured.
- **BLE-first sync** using a binary CRC-framed protocol with bonding (LE Secure Connections), pipelined reads (about 50 KB/s) and resume. The same protocol also runs over USB.
- **On-device AI:** speech recognition with NVIDIA Parakeet TDT v3 or Canary 180M Flash through [sherpa-onnx](https://github.com/k2-fsa/sherpa-onnx), plus titles and folder sorting with Qwen3.5 (2B or 0.8B) through llama.cpp. Everything runs offline on the phone.
- **Claude routine:** a scheduled prompt picks up new transcripts from R2 and writes a summary, a task checklist, appointments and a cleaned-up transcript. Folders can carry their own instruction, such as "write this as an email to my team".
- **OTA updates** with A/B slots, a self-test and automatic rollback, over BLE or USB.

## The app: local models at work

The Android app (Flutter) pairs with the device, syncs recordings, plays them back and runs the whole AI chain on the phone. The UI is in German, because the device's owner dictates in German.

<table>
<tr>
<td align="center" width="25%"><img src="docs/media/app/app_list.png" alt="Recordings list with AI titles, folders and status chips"></td>
<td align="center" width="25%"><img src="docs/media/app/app_detail.png" alt="Recording detail with player and on-device transcript"></td>
<td align="center" width="25%"><img src="docs/media/app/app_speech_models.png" alt="Speech recognition model picker"></td>
<td align="center" width="25%"><img src="docs/media/app/app_assistant.png" alt="AI assistant settings with local LLM"></td>
</tr>
<tr>
<td><sub><b>Recordings.</b> Titles such as "Milch, Brot, Kaffee" and the folders (Ideen, Einkauf, Erledigen) come from the local LLM. The newest clip is being transcribed right now.</sub></td>
<td><sub><b>Detail.</b> Opus playback and the transcript, produced on the phone by Parakeet (German).</sub></td>
<td><sub><b>Speech recognition.</b> Pick and download an ASR model: Parakeet TDT v3 (640 MB) or Canary 180M Flash (198 MB). "All models run offline on the phone."</sub></td>
<td><sub><b>AI assistant.</b> Qwen3.5 2B or 0.8B (GGUF, llama.cpp) for automatic titles and folder sorting. Your own titles and folders are never overwritten.</sub></td>
</tr>
</table>

How the on-device chain works:

1. **Transcription.** The Opus audio is decoded and resampled, then transcribed by sherpa-onnx (int8 ONNX models, CPU). The result is saved as Markdown with YAML front matter next to the audio. On a desktop CPU Parakeet runs at a real-time factor of about 0.24 to 0.3, so phones stay well below real time.
2. **Assistant.** The LLM receives the transcript and your folder list. Its answer is forced through a JSON schema (GBNF), so the folder is always one of yours or "Unsortiert" (unsorted). The model is released after each run to free RAM.
3. **Upload.** Audio and transcript go to Cloudflare R2. Claude only ever sees text, because Claude cannot listen to audio.

Models are downloaded on demand from Hugging Face, checked against their SHA-256 and stored in the app's private storage.

> The screenshots are rendered from the real app widgets by a Flutter test with sample data: `tests/app/test/ui/readme_screenshots_test.dart`.

## Hardware

<table>
<tr>
<td width="50%"><img src="docs/hardware/v2/kicad/render/platine_top.png" alt="V2 PCB, battery side: ESP32-C6-MINI module, charger, SD-NAND, USB-C"></td>
<td width="50%"><img src="docs/hardware/v2/kicad/render/platine_bottom.png" alt="V2 PCB, front side: RGB LED, passives, test pads"></td>
</tr>
<tr>
<td><sub><b>Battery side.</b> ESP32-C6-MINI module with the antenna end kept free, the two microphones in the upper corners (they listen through holes in the board), charger, regulator, SD-NAND and the mid-mount USB-C socket. The LiPo cell sits directly behind this side.</sub></td>
<td><sub><b>Front.</b> Only flat parts: the RGB LED behind a window in the lid, 0402 passives and test pads. 22 × 33 × 0.8 mm, 4 layers, assembled on both sides by JLCPCB.</sub></td>
</tr>
</table>

<div align="center">
<img src="docs/hardware/v2/mechanics/Gehaeuse_V3_Front.png" alt="Enclosure V3, front with microphone ports and LED window" width="420">
<br><sub><b>Enclosure V3</b>, 24.7 × 35.7 × 10.95 mm, two printed parts (shell and back lid). Front with the two microphone ports and the LED window; the button is a flexible tongue in the side wall.</sub>
</div>

| Function | Part |
|---|---|
| MCU | ESP32-C6-MINI-1-N4 (RISC-V 160 MHz, BLE 5, 4 MB flash), 32 kHz crystal for low-power BLE sleep |
| Microphones | 2× Infineon IM73D122V01 PDM MEMS (73 dB SNR, bottom port), one data line, decimated in software |
| Audio storage | 4 GB SD-NAND (CSNP32GCR01-BOW, SPI mode) behind a load switch, off when idle |
| UI | one side button, RGB LED on the front, coin vibration motor |
| Power | 1S LiPo 402025 ~150 mAh, BQ25185 power-path charger with undervoltage cut-off, RT9080 LDO (2 µA Iq), battery voltage sense, USB-C with ESD protection (also console and flashing) |

Schematic, layout, pin map, BOM, ordering notes for JLCPCB, the enclosure and the bring-up plan are in [`docs/hardware/v2/`](docs/hardware/v2/README.md) (in German); the schematic as PDF: [`dictula_v2_schaltplan.pdf`](docs/hardware/v2/kicad/fab/dictula_v2_schaltplan.pdf).

### Hardware V1

The first board, built and in use. Same app, same protocol, same firmware (built for the ESP32-C3).

<details>
<summary><b>Pictures, parts and schematic of V1</b> (click to expand)</summary>

<div align="center">
<img src="docs/media/hardware/dictula_turntable.gif" alt="Dictula V1 enclosure turning and opening to show the PCB" width="560">
<br><sub>Enclosure V2 with the scanned V1 PCB inside · <a href="docs/media/hardware/dictula_turntable.mp4">full-resolution video (MP4)</a></sub>
</div>

<table>
<tr>
<td width="50%"><img src="docs/media/hardware/dictula_exploded.png" alt="Exploded view: lid, PCB with battery in the base, button cap"></td>
<td width="50%"><img src="docs/media/hardware/pcb_scan.png" alt="3D scan of the assembled V1 PCB with the LiPo cell underneath"></td>
</tr>
<tr>
<td><sub><b>Enclosure V2</b>, 53.25 × 27.65 × 12.15 mm, three printed parts: base, glued-on lid and button cap.</sub></td>
<td><sub><b>The V1 PCB</b> as a 3D scan (about 37 × 23 mm), with USB-C, the ESP32-C3-MINI module, the flash chip and the LiPo cell underneath.</sub></td>
</tr>
</table>

| Function | Part |
|---|---|
| MCU | ESP32-C3-MINI-1-N4 (RISC-V 160 MHz, BLE 5, 4 MB flash) |
| Microphones | 2× ICS-43434 I2S MEMS (left + right, mixed to mono) |
| Motion wake | LSM6DSL IMU (I2C, INT1 wakes the chip from deep sleep) |
| Audio storage | W25Q128JV, 16 MB SPI NOR flash (about 132 min at 16 kbps) |
| UI | one push button, red + green LED |
| Power | 1S LiPo 200 mAh, TP4054 charger, LDO, USB-C (also console and flashing) |

Standby about 33 days (light sleep) or 50 to 74 days (deep sleep with motion wake), calculated.

![Schematic Dictula V1](docs/hardware/schematic.png)

Print files, assembly steps and enclosure notes: [`docs/hardware/`](docs/hardware/README.md) (in German).

</details>

## Architecture

```mermaid
flowchart LR
    subgraph Device["Dictula V2 (ESP32-C6)"]
        MIC["2× PDM mic<br/>decimated to 16 kHz"] --> DSP["DSP<br/>mix · HPF · limiter"] --> OPUS["Opus 24 kbps"] --> RING[("4 GB SD-NAND<br/>log ring")]
    end
    subgraph Phone["Android app (Flutter)"]
        SYNC["BLE sync"] --> ASR["ASR on-device<br/>Parakeet / Canary<br/>(sherpa-onnx)"] --> LLM["LLM on-device<br/>Qwen3.5<br/>(llama.cpp)"] --> UP["Upload"]
    end
    subgraph Cloud["Your cloud"]
        R2[("Cloudflare R2<br/>inbox/ · results/")] <--> CLAUDE["Claude routine<br/>summary · tasks · dates"]
    end
    RING -- "BLE / USB<br/>CRC-framed protocol" --> SYNC
    UP -- "audio + transcript" --> R2
```

| Part | Folder | Stack |
|---|---|---|
| Firmware | [`firmware/`](firmware/) | C11, ESP-IDF v6.1.1, NimBLE, `esp_pm`; one firmware for both boards (V1 ESP32-C3, V2 ESP32-C6), with a portable core (`dictula_core`) that is unit-tested on the host |
| CLI | [`tools/dictula_cli/`](tools/dictula_cli/) | Python ≥ 3.12 with uv. Reference client for PCM dumps, pulling recordings, OTA, config and R2 |
| App | [`app/`](app/) | Flutter, Android only: `universal_ble`, `sherpa_onnx`, `llamadart`, `just_audio` |
| Pipeline | [`pipeline/routine.md`](pipeline/routine.md) | Prompt for a scheduled Claude routine that reads and writes R2 |

Specs: [protocol](docs/protocol.md) · [flash format](docs/flash-format.md) · [architecture and measurements](docs/architecture.md) · [cloud setup](docs/cloud-setup.md) · [design system](docs/design.md) (in German).

## Getting started

```bash
uv sync                                                        # Python dev environment (.venv)
cd firmware; ..\tools\scripts\idf.ps1 build                    # build firmware for V1 (ESP-IDF v6.1.1)
cd firmware; ..\tools\scripts\idf.ps1 -B build_v2 -D SDKCONFIG=sdkconfig.v2 build   # build for V2 (once before: set-target esp32c6)
cd firmware; ..\tools\scripts\idf.ps1 -p COM5 flash            # flash over USB
uv run dictula pull --port COM5 --out recordings               # pull recordings (Ogg Opus + JSON)
uv run dictula ota firmware/build/dictula.bin --port COM5      # firmware update over the protocol
cd app && flutter run                                          # Android app
```

To use the device: **hold** the button to record, **click** it once for status and to start BLE advertising, and **triple-click** it to open the pairing window.

## Testing

The project is developed test-first. Protocol and flash-format test vectors live in `tests/vectors/` and are checked in all three languages.

```bash
cmake -S tests/firmware -B tests/firmware/build -G Ninja && cmake --build tests/firmware/build && ctest --test-dir tests/firmware/build   # firmware core (Unity)
uv run pytest                                                  # CLI
cd tests/app && flutter test                                   # app
```

Details are in [`docs/testing.md`](docs/testing.md).

## Status

A personal project for a single user, device and phone. Firmware, sync, app, on-device transcription, the AI assistant, R2 upload and OTA are done and run on V1. Hardware V2 is fully designed (schematic, layout, manufacturing files, enclosure, firmware support including the SD-NAND log); ordering and bring-up are next ([`docs/hardware/v2/bring-up.md`](docs/hardware/v2/bring-up.md)). Some hardware and phone checks are still open (see [`docs/test-checklist.md`](docs/test-checklist.md)). Battery figures are calculated from datasheet values and haven't been measured yet. Progress is tracked in [`Roadmap/`](Roadmap/README.md).

The documentation in `docs/` and the code comments are in German; this README is the English overview.
