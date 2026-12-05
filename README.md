<div align="center">

<img src="docs/media/hardware/dictula_closed.png" alt="Dictula pocket voice recorder" width="560">

# Dictula

**A pocket voice recorder that turns spoken thoughts into sorted, actionable notes, with speech recognition and AI running on your phone.**

ESP32-C3 firmware in C · Flutter Android app · on-device ASR + LLM · Cloudflare R2 · Claude routine

</div>

---

Hold the button for a second and talk. Let go and the recording is saved, Opus-compressed, on 16 MB of flash. The next time your phone is nearby, the Android app pulls the recordings over Bluetooth LE. It transcribes them **locally** with a speech model, and a **local** language model gives each note a title and files it into one of your folders. Then the app uploads audio and transcript to your own Cloudflare R2 bucket, where a scheduled Claude routine writes summaries, to-dos and appointments.

No audio leaves the phone for transcription, and the device itself needs no Wi-Fi, account or cloud service.

<div align="center">
<img src="docs/media/hardware/dictula_turntable.gif" alt="Dictula enclosure turning and opening to show the PCB" width="640">
<br><sub>Enclosure V2 with the scanned PCB inside · <a href="docs/media/hardware/dictula_turntable.mp4">full-resolution video (MP4)</a></sub>
</div>

## Highlights

- **Push-to-talk:** hold 1 s to record (0.5 to 2 s, configurable), with a pre-roll buffer so the first word isn't cut off. Clips under 1 s are discarded.
- **Weeks of standby** on a 200 mAh cell: automatic light sleep with button wake (about 33 days, calculated) or deep sleep with motion wake through the IMU (about 50 to 74 days, calculated).
- **About 132 minutes** of speech on the 16 MB NOR flash: Opus at 16 kbps, 16 kHz mono, both MEMS microphones mixed. If power fails mid-recording, the log ring recovers every complete frame already written.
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
<td width="50%"><img src="docs/media/hardware/dictula_exploded.png" alt="Exploded view: lid, PCB with battery in the base, button cap"></td>
<td width="50%"><img src="docs/media/hardware/pcb_scan.png" alt="3D scan of the assembled PCB with the LiPo cell underneath"></td>
</tr>
<tr>
<td><sub><b>Enclosure V2</b>, 53.25 × 27.65 × 12.15 mm, three printed parts: base, glued-on lid and button cap. The PCB and battery are a 3D scan of the real board.</sub></td>
<td><sub><b>The PCB</b> as a 3D scan (about 40 × 27 mm), with USB-C, the ESP32-C3-MINI module, the flash chip and the LiPo cell underneath.</sub></td>
</tr>
</table>

| Function | Part |
|---|---|
| MCU | ESP32-C3-MINI-1-N4 (RISC-V 160 MHz, BLE 5, 4 MB flash) |
| Microphones | 2× ICS-43434 I2S MEMS (left + right, mixed to mono) |
| Motion wake | LSM6DSL IMU (I2C, INT1 wakes the chip from deep sleep) |
| Audio storage | W25Q128JV, 16 MB SPI NOR flash |
| UI | one push button, red + green LED |
| Power | 1S LiPo 200 mAh, TP4054 charger, LDO, USB-C (also console and flashing) |

<details>
<summary><b>Schematic</b> (click to expand)</summary>

![Schematic Dictula V3](docs/hardware/schematic.png)

</details>

The board is final. Print files (STL, 3MF, STEP), assembly steps and the enclosure design notes are in [`docs/hardware/`](docs/hardware/README.md) (in German).

## Architecture

```mermaid
flowchart LR
    subgraph Device["Dictula (ESP32-C3)"]
        MIC["2× MEMS mic<br/>I2S 16 kHz"] --> DSP["DSP<br/>mix · HPF · limiter"] --> OPUS["Opus 16 kbps"] --> RING[("16 MB flash<br/>log ring")]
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
| Firmware | [`firmware/`](firmware/) | C11, ESP-IDF v6.1.1, NimBLE, `esp_pm`; a portable core (`dictula_core`) that is unit-tested on the host |
| CLI | [`tools/dictula_cli/`](tools/dictula_cli/) | Python ≥ 3.12 with uv. Reference client for PCM dumps, pulling recordings, OTA, config and R2 |
| App | [`app/`](app/) | Flutter, Android only: `universal_ble`, `sherpa_onnx`, `llamadart`, `just_audio` |
| Pipeline | [`pipeline/routine.md`](pipeline/routine.md) | Prompt for a scheduled Claude routine that reads and writes R2 |

Specs: [protocol](docs/protocol.md) · [flash format](docs/flash-format.md) · [architecture and measurements](docs/architecture.md) · [cloud setup](docs/cloud-setup.md) · [design system](docs/design.md) (in German).

## Getting started

```bash
uv sync                                                        # Python dev environment (.venv)
cd firmware; ..\tools\scripts\idf.ps1 build                    # build firmware (ESP-IDF v6.1.1)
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

A personal project for a single user, device and phone. Firmware, sync, app, on-device transcription, the AI assistant, R2 upload and OTA are done. Some hardware and phone checks are still open (see [`docs/test-checklist.md`](docs/test-checklist.md)). Battery figures are calculated from datasheet values and haven't been measured yet. Progress is tracked in [`Roadmap/`](Roadmap/README.md).

The documentation in `docs/` and the code comments are in German; this README is the English overview.
