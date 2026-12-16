# Task_35: Firmware – Board-Unterstützung Hardware V2

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_35.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Die Firmware baut für V1 (ESP32-C3) und V2 (ESP32-C6) aus demselben Quellstand. Auf V2 laufen Aufnahme über PDM, RGB-LED, Vibration, Taster-Wake, Akkumessung und Ladestatus. App und CLI erkennen die Hardware-Version.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_33 archiviert (finale Pinbelegung). Der PDM-Dezimierer entsteht hier (Task_31 ist entfallen, E6).
- **Firmware heute:** Board-Spezifisches liegt in `dictula_hal` (`hal_pins.h`, Taster, LED, Mikrofon, NOR, IMU); der Kern ist plattformfrei.
- **Protokoll:** Hardware-Version in `HELLO`/`STATUS` ist eine Protokolländerung → Spezifikation (`docs/protocol.md`) und Testvektoren in C, Python und Dart (`AGENTS.md`).

## Research vorab

- PDM-Dezimierung in Software: CIC + FIR-Kompensation vs. FIR mit Nachschlagetabellen, Festkomma, CPU-Budget neben Opus (Ziel < 60 % gesamt), Taktwahl 768 kHz (Low-Power-Fenster IM73D122) oder 1,536 MHz; ESP-IDF-Rohmodus (`I2S_PDM_RX_SLOT_RAW_FMT_DEFAULT_CONFIG`, Stereo, Bit-Reihenfolge der Slots). Testorakel: Sinus über Sigma-Delta-Modulator → SNR/THD, L/R-Trennung. Aufarbeitung in `docs/research/Task_35-pdm-dezimierung.md`.

## Umfang

**Gehört dazu:**

- Kconfig-Board-Auswahl, Ziel `esp32c6`, Pins je Board, Build-Befehle in `docs/testing.md`/`AGENTS.md`.
- PDM-Dezimierer im Kern (`dictula_core/pdm_decim`), TDD mit Host-Tests und Vektoren; `hal_mic` für PDM roh; `hal_led` RGB (LEDC-PWM, Farben aus `led_pattern`); neues Haptik-Muster im Kern + `hal_haptic`; Vibration gesperrt, solange Mikrofone laufen.
- Taster auf LP-GPIO: Light Sleep mit 32-kHz-Quarz als Standard, Deep Sleep mit Taster-Wake; IMU-Pfad auf V2 abgeschaltet.
- Akkuspannung per ADC (Kalibrierung), Ladestatus; Akkumodell nutzt Messwerte, wenn vorhanden.
- Opus-Bitrate auf V2 standardmäßig 24 kbps (E7), als Geräteeinstellung 16/24/32 kbps (CONFIG-Schlüssel, App-Einstellung).
- App/CLI: Hardware-Version anzeigen; Einstellungen, die es nur auf V1 gibt (IMU-Schwelle, DEEP_IMU), auf V2 ausblenden.

**Gehört nicht dazu:**

- Speicher auf SD-NAND (Task_36).

## Tests

- Unity/CTest für neue Kernmodule (PDM-Dezimierer, Haptik-Muster, Farbmuster, Akkuspannung → Prozent), Protokollvektoren in allen drei Sprachen, flutter_test für die Anzeige. V1-Build und alle bestehenden Tests bleiben grün.

## Akzeptanzkriterien

- Beide Builds bauen; Tests grün; Prüfungen am V2-Gerät in `docs/test-checklist.md` (laufen in Task_37).

## Notizen zu diesem Task

- 2026-12-15: Research in `docs/research/Task_35-pdm-dezimierung.md`: zweistufiger FIR (8-bit-LUT auf dem Bitstrom bis 48 kHz, dann 96 Taps ÷3), kein CIC. Filter erzeugt `tools/scripts/gen_pdm_filters.py` (nur stdlib, Kaiser). Host-Messung mit Sigma-Delta-Orakel: SNR 64 dB (768 kHz) bzw. 80 dB (1,536 MHz) bei 1 kHz, Sperrbereich −75 dBFS. CPU geschätzt 8–12 %.
- Nutzerwunsch während des Tasks (2026-12-15): MCU frei wählbar, wichtig sind messbarer Akkustand und Deep Sleep für langes Liegen. Entscheidung: C6 bleibt (Begründung `docs/architecture.md`, Abschnitt „Hardware V2“). Abweichend vom Umfang ist **Deep Sleep mit Taster-Wake der V2-Standard** (`sleep_mode` = 1, ~17 µA, ~10 Monate); Light Sleep bleibt wählbar. Akku-Prozent auf V2 aus der Messung (`batt_meter`), nicht aus dem Modell.
- Protokoll: HELLO hängt `hw` (u8) an (fehlt = V1, Protokollversion bleibt 1), STATUS-Bit 4 = lädt, CONFIG-Schlüssel 7 = `opus_kbps` (16/24/32). Vektoren neu (`hello_v2`, Config-Fälle), geprüft in C, Python, Dart. `hw` liegt als Modulzustand (`proto_set_hardware`) statt im `proto_hello_t`, weil `test_proto.c` die Struktur positionsweise füllt (`-Werror=missing-field-initializers`).
- Neue Kernmodule mit Tests: `pdm_decim`, `haptic`, `batt_meter`, `sleep_pins_deep_v2`, `dcfg_defaults_hw`. HAL: Kconfig-Board, `hal_haptic`, `hal_batt`, RGB per LEDC, PDM roh in `hal_mic`, IMU/NOR-Stubs auf V2. Neue IDF-Komponenten `esp_driver_ledc`, `esp_adc` (IDF-intern, begründet in `docs/architecture.md`).
- Farbmuster: `led_pattern` bleibt unverändert (Rot/Grün/Gelb wie V1); Blau ist in `hal_led` vorhanden, aber noch keinem Zustand zugeordnet.
- Builds: V1 (`build/`) 0xc9670 B, V2 (`build_v2/`, `sdkconfig.v2`) 0xed390 B, beide ohne Warnungen in Projektcode. Auf dem C6 nötig: `CONFIG_ESP_PHY_MAC_BB_PD=y` (sonst `#error` in `bt.c`), `gpio_deep_sleep_hold_en` gibt es dort nicht (Halten je Pin genügt, `SOC_GPIO_SUPPORT_HOLD_SINGLE_IO_IN_DSLP`).
- App: Zeile „Hardware“, „Audioqualität“ (16/24/32 kbps, nur wenn die Firmware Schlüssel 7 kennt), auf V2 Schlafmodus „Knopf/Tiefschlaf“ ohne IMU-Einstellungen, Akku „gemessen · lädt“ ohne „Akku ist voll“. CLI: `status` zeigt Hardware und gemessen/geschätzt/lädt, `config get` überspringt unbekannte Schlüssel älterer Firmware.
- Tests: CTest 22/22, pytest 208 + 1 übersprungen, flutter test 263 (+15 übersprungen), ruff, clang-format, dart format, flutter analyze sauber.
- Nicht am Gerät geprüft (keine V2-Platine): Prüfliste `docs/test-checklist.md`, Abschnitt 7 (läuft in Task_37).

## Erkenntnisse für Folge-Agenten

- V2 bauen: aus `firmware/` `..\tools\scripts\idf.ps1 -B build_v2 -D SDKCONFIG=sdkconfig.v2 build`. `set-target` scheitert an einem gesperrten `build_v2/bootloader`, wenn der Ordner schon existiert; dann nur `build` aufrufen (Ziel steht in `sdkconfig.v2`).
- `idf.ps1` aus Bash/Agenten nur mit `powershell -NoProfile -ExecutionPolicy Bypass -File ..\tools\scripts\idf.ps1 …` starten.
- Auf V2 meldet der Speicher `NOT_SUPPORTED`, bis Task_36 `hal_sd`/Flash-Format 3 liefert; `power.c`/`main.c` behandeln das wie einen Speicherfehler (Fehler-LED, Motor-Fehlermuster).
- Hängt ein leerer Ordner unter `tests/app/.dart_tool/hooks_runner/shared/llamadart/build/` fest („Building native assets failed“), den leeren Ordner löschen.
- Neue Firmware-Merkmale, die V1 nicht hat, über `HAL_HW_V2` in HAL/`main` trennen; Kernmodule bleiben boardfrei und bekommen Werte übergeben.
