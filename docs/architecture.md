# Dictula – Tech-Stack und Architektur (Stand 2026-12-02)

> Wann lesen: vor Strukturänderungen, neuen Komponenten oder Abhängigkeiten, und immer, wenn du Hardware, Pins, Codec, Speicherformat, Transfer oder Sleep anfasst.

## Tech-Stack

| Teil | Ordner | Sprache / Runtime | Framework / Werkzeuge |
|---|---|---|---|
| Firmware | `firmware/` | C (C11) | ESP-IDF **v6.1.1** (gepinnt), NimBLE, `esp_pm` |
| Firmware-Kern | `firmware/components/dictula_core` | C, ohne IDF-Includes | host-testbar mit Unity + CMake/CTest |
| CLI | `tools/dictula_cli/` | Python ≥ 3.12 (lokal 3.15) | uv, `.venv` im Projektroot, installierbares Paket (hatchling) mit Befehl `uv run dictula`; `pyserial` für USB; BLE später über `bleak` |
| App | `app/` | Dart 3.13 / Flutter 3.47 | nur Android (Paket `de.dictula.dictula`); BLE `universal_ble`, Ablage `shared_preferences`/`path_provider`, Foreground Service `flutter_foreground_task`, Wiedergabe `just_audio`, Teilen `share_plus`, Spracherkennung `sherpa_onnx`, Sprachmodell `llamadart` (Task_23), Zugangsdaten `flutter_secure_storage`, Dateiauswahl `file_picker` (Begründung im Abschnitt App) |
| Cloud | – | – | Cloudflare R2, ggf. Worker (Task_18), Claude-Routine |

## Umgebung

- **Python:** ausschließlich über die projektlokale `.venv`, verwaltet mit `uv` (`uv sync`, `uv run …`). Nie global installieren.
- **ESP-IDF:** v6.1.1, geklont nach `%USERPROFILE%\esp\esp-idf-v6.1.1` (`git clone -b v6.1.1 --depth 1 --recursive --shallow-submodules`), Tools per `install.ps1 esp32c3` nach `%USERPROFILE%\.espressif`. **Python 3.12 nötig** (ESP-IDF unterstützt die systemweite 3.15 nicht); verwendet wird der von uv verwaltete Interpreter `%APPDATA%\uv\python\cpython-3.12-windows-x86_64-none`. Aufruf immer über den Wrapper `tools/scripts/idf.ps1` (setzt Python, sourct `export.ps1`, ruft `idf.py` mit dem IDF-venv auf); Pfade über `DICTULA_IDF_PATH` / `DICTULA_IDF_PYTHON_DIR` überschreibbar.
- **Serielle Konsole ohne Terminal:** `tools/scripts/serial_capture.py <COM> [sek] [--reset]` (läuft mit dem IDF-venv-Python, das pyserial mitbringt). Das Board meldet sich als USB-Serial-JTAG (VID 303A, PID 1001), am Entwicklungs-PC als COM5.
- **Flutter/Dart:** systemweit installiert (`flutter --version`).
- **Host-C:** MinGW-w64 gcc + CMake + Ninja (vorhanden). `clang-format` 23 kommt als Python-Dev-Abhängigkeit (`uv run clang-format`), weil ESP-IDF es nicht mitliefert und so die Version gepinnt ist.

## Erster Implementierungsschritt

- Firmware (Task_03, erledigt; FreeRTOS-Tick 1 kHz seit Task_06): Projekt von Hand unter `firmware/` angelegt, Ziel `esp32c3` in `sdkconfig.defaults`; Partitionstabelle `firmware/partitions.csv` (nvs, otadata, phy_init, ota_0/ota_1 je 1,875 MB).
- App (Task_12, erledigt): `flutter create --platforms=android --org de.dictula --project-name dictula --empty app`; Testpaket `tests/app/` von Hand.

Taschen-Diktiergerät: Button 1 s halten → Aufnahme, solange gehalten. Aufnahmen werden komprimiert im externen Flash gespeichert, per BLE mit der Android-App synchronisiert, von dort in die Cloud geladen und von einer Claude-Routine (Abo) weiterverarbeitet.

> Strom-/Laufzeitzahlen sind Rechnungen aus Datenblatt-Typwerten, keine Messungen. Werden in M4 gemessen.

## Hardware (final, nicht änderbar)

> Gilt für die gefertigte Platine V1. Die zweite Generation (ESP32-C6, PDM-Mikrofone, SD-NAND, RGB-LED, Vibration) ist in Planung: `docs/hardware/v2/README.md`.

| Funktion | Bauteil | GPIO |
|---|---|---|
| MCU | ESP32-C3-MINI-1-N4 (4 MB intern, RISC-V 160 MHz, Wi-Fi, BLE 5) | – |
| Mikrofone | 2× ICS-43434 I2S (U4 = links, LR=GND; U5 = rechts, LR=3V3) | SCK=2, WS=3, SD=4 (100k Pulldown) |
| IMU | LSM6DSL, I2C 0x6A, 4,7k Pullups | SDA=6, SCL=7, INT1=5 |
| Audio-Flash | W25Q128JV 16 MB, SPI2 | CS=21, CLK=0, MOSI=20, MISO=1 |
| LED rot / grün | Anode an 3V3, 330 Ω, **aktiv LOW** | 10 / 8 |
| Button | gegen GND, interner Pull-up (auch BOOT-Strap) | 9 |
| USB-C | USB-Serial/JTAG (Konsole + Flashen) | D−=18, D+=19 |
| Power | 1S LiPo **200 mAh**, TP4054-Lader (CHRG n.c.), LDO AP2112K/ME6211 (EN fest an BAT) | – |

Bekannte Eigenheiten (akzeptiert):
- Kein Akkuspannungs-Messpfad → Akkustand nur per Software-Schätzung (Zustandszeiten × Ströme) + späte Brownout-Warnung.
- GPIO20/21 = UART0-Pins sind Flash-Pins → Konsole **nur** über USB-Serial-JTAG.
- Kein Reset-Taster / Schalter → RTC-Watchdog immer aktiv.
- Kein 32-kHz-Quarz → Uhrzeit wird bei jedem App-Connect synchronisiert, Zeitstempel nachträglich linear korrigiert.

## Entscheidungen

| Thema | Entscheidung |
|---|---|
| Framework | **ESP-IDF** (stabile Version pinnen), NimBLE, `esp_pm`. Portabler C-Kern (`dictula_core`) mit Host-Tests (Unity). |
| Codec | **Opus** 16 kbps VBR, SILK, 16 kHz mono, 20 ms Frames, Complexity 0, Fixed-Point über `esphome/micro-opus` 0.4.1 (libopus 1.5, `CONFIG_OPUS_USE_ALLOCA`, Encoder-Task mit 40 KB Stack) → ~132 min auf 16 MB. **Am Gerät gemessen (Task_07): Echtzeitfaktor 2,59**, Ø 7,7 ms / max 9,4 ms pro 20-ms-Frame, 15 KB Heap, ~21 KB Stack, Ø 14,9 kbps, Pre-Skip 312. Fallback IMA-ADPCM (Codec-ID 1, 164 B/Frame, ~33 min) im Kern, umschaltbar. Codec-ID im Sektor-Header. Research: `docs/research/Task_07-opus-adpcm.md`. |
| Audio-DSP | Beide Mics stereo einlesen, (L+R)/2, Hochpass ~100 Hz, feste Verstärkung + Soft-Limiter. |
| Speicher | Format: `docs/flash-format.md` (Task_06). Eigener **Raw-Log-Ring** auf W25Q128 (4-KB-Sektoren, Header mit seq/rec_id/Zeit/Codec/CRC, Zustände OPEN→CLOSED→SYNCED→DISCARDED als Bit-Clears). Vorgelöschter Sektor-Pool. Kein LittleFS. Interner Flash: 2 OTA-Slots + NVS. |
| Transfer | Protokoll: `docs/protocol.md` (v1, Task_08; USB umgesetzt, ~75 KB/s). **BLE-first**: ein binäres, CRC-gerahmtes Protokoll (`HELLO, SET_TIME, STATUS, LIST, READ, COMMIT, DISCARD, CONFIG_GET/SET, OTA_*`), auch über USB-CDC. BLE Bonding (LE Secure Connections), Pairing-Fenster nur per physischer Geste. Wi-Fi-SoftAP-Turbo nur optional, wenn BLE in der Praxis zu langsam ist. |
| Sleep | In der App wählbar (`sleep_mode`): **LIGHT_BUTTON** (Default, ~215 µA, ~33 Tage Standby) oder **DEEP_IMU** (Deep Sleep, Wake über LSM6DSL INT1/GPIO5, danach Wachfenster im Light Sleep; ~96–136 µA, ~50–74 Tage). GPIO9 kann beim C3 nicht aus Deep Sleep wecken. |
| Bedienung | Hold-Schwelle 1 s (App: 0,5–2 s), Pre-Roll-Puffer ab Tastendruck, Kurzklick = Status + BLE-Advertising, Aufnahmen < 1 s verworfen. **Notizen (Task_26):** jedes Halten hängt ein Segment an die offene Notiz (Folgesegmente mit Piepton), ein Tipp (jeder Druck kürzer als die Hold-Schwelle) oder „Synchronisieren“ am Handy (`NOTE_CLOSE`) schließt sie ab, sonst nach `note_timeout_min` (Default 10 min, in der App abschaltbar: 0 = nur manuell), USB, Speicher voll oder Neustart. |
| Handy | **Android** (Flutter). Hintergrund-Sync per Foreground Service. |
| Claude-Pipeline | App lädt Audio (+ Transkript) in Cloud-Speicher (Google Drive oder R2, offen). Claude-Routine im Abo holt neue Dateien geplant/ereignisbasiert ab. **Claude kann Audio nicht selbst transkribieren** → Transkription auf dem Handy (whisper.cpp / sherpa-onnx) oder in der Pipeline nötig. |

## Audio-Pegel und Mikrofone (Task_05)

- I2S Philips, Master, 16 kHz, 32-Bit-Slots stereo (BCLK 1,024 MHz). Die ICS-43434 liefern bei 16 kHz auf beiden Kanälen Daten (Probe am Board: L ≈ R ≈ 1 900 LSB24 RMS Raumrauschen); 32/48 kHz + Dezimierung ist daher nicht nötig. Erste 100 ms nach Mic-Start werden verworfen.
- DSP (`dictula_core/audio_dsp`): (L+R)/2 → Butterworth-Hochpass 100 Hz (Q30-Biquad, int64) → Verstärkung Q8 → weicher Limiter ab 24 576 → int16.
- Standardverstärkung **+24 dB** (`AUDIO_GAIN_DEFAULT_Q8`). Gemessen mit +18 dB im ruhigen Raum: Grundrauschen −55 dBFS; Sprache in 10–30 cm landet rechnerisch bei −26 … −36 dBFS (Empfindlichkeit −26 dBFS @ 94 dB SPL). Feinabstimmung, sobald der Nutzer echte Sprachmitschnitte gehört hat.
- Debug-Mitschnitt: `uv run dictula dump-pcm --port COM5 --seconds N [--stereo] [--button] --out x.wav`; Rahmenformat in `tools/dictula_cli/pcm_stream.py`. 60 s Mitschnitt ohne Drops belegt (2026-12-02).
- Offen: ob der ICS-43434 bei 1 MHz BCLK in einem Low-Power-Modus läuft (Datenblatt in Task_09 prüfen, Strommessung fehlt).

## Aufnahme-Pipeline (Task_07)

`main/recorder.c`: Capture-Task (I2S + DSP, Prio 10) → Queue mit 25 PCM-Frames (500 ms) → Encoder-Task (Opus, Prio 8, 40 KB Stack) → Ringpuffer 16 KB → Writer-Task (dlog, Prio 7).

- **Pre-Roll:** Bei ARM starten die Mics (erste 100 ms Einschwingen werden verworfen); die Pakete bleiben im Ringpuffer, bis RECORD_START kommt. Kurzklick/Abbruch verwirft sie, ohne den Flash anzufassen.
- **Ende:** RECORD_STOP (nach 250 ms Nachlauf) stoppt die Mics; eine Ende-Markierung läuft durch die Pipeline, der Writer schließt die Aufnahme. DISCARD markiert sie zusätzlich als `discarded`.
- **Speicher voll:** beim Öffnen → keine Aufnahme + Muster „Speicher voll“; mitten in der Aufnahme → Bisheriges bleibt gespeichert.
- **Leerlauf:** Der Writer löscht ca. 1 Sektor/s in den Pool (Ziel 64).
- **Metadaten:** `boot_id` zählt in NVS bei jedem Boot hoch; `rtc_ms` = Druckzeitpunkt; `next_rec`/`next_seq` werden nach jedem Öffnen in NVS gesichert (`dlog_set_id_floor`).
- Entwicklungsbefehle: `REC <s>` (simuliertes Halten), `BENCH <frames> <o|a>` (Echtzeitfaktor), `DLOGWIPE` (alle Aufnahmen verwerfen).

## Sync und Zeitbasis (Task_08)

- `dictula_core/proto`: Rahmen (Magic `D1 C7`, CRC-32), Payloads, Dispatcher mit Backend-Interface; `main/sync.c` implementiert das Backend (dlog, Zeitbasis, Konfiguration in NVS) und nimmt Bytes vom USB-Kommandotask (`pcm_dump.c`) bzw. später BLE entgegen.
- `dictula_core/timebase`: bis zu 8 Anker `(boot_id, rtc_ms, unix_ms)` in NVS (`timebase`); lineare Drift-Korrektur zwischen Ankern derselben Boot-Sitzung. Ohne Anker in der Sitzung bleibt die Zeit „unbekannt“ (`time_flags` 0).
- CONFIG key 1 = Haltezeit (NVS `hold_ms`), wird in der Hauptschleife übernommen, sobald die FSM im Ruhezustand ist.
- CLI: `dictula status|set-time|pull` (`tools/dictula_cli/client.py`, `pull.py`, `media.py`); Ogg-Opus-Verpackung nach RFC 7845 mit Pre-Skip 312, ADPCM wird zu WAV dekodiert.

## Energiesparen und Akku (Task_09)

- `esp_pm` mit automatischem Light Sleep (Tickless Idle, 40–160 MHz). Wake: GPIO9 Level LOW (`gpio_wakeup_enable` + Level-Interrupt, der sich bis zum Loslassen selbst sperrt). Pull-up von GPIO9 und CS des Flash bleiben im Schlaf aktiv (`gpio_sleep_sel_dis`).
- Schlafregeln im Kern (`dictula_core/power_policy`): kein Schlaf bei Aufnahme (inkl. Pre-Roll), BLE-Sync, laufendem LED-Muster, aktivem Button und solange USB verbunden ist bzw. vor weniger als 3 s getrennt wurde (USB-Serial-JTAG funktioniert im und nach dem Light Sleep nicht).
- Während Aufnahme: PM-Locks `ESP_PM_CPU_FREQ_MAX` + `NO_LIGHT_SLEEP` (`power_busy_acquire/release`).
- Peripherie im Standby: W25Q128 in Deep Power-Down außerhalb von `storage_lock/unlock`, LSM6DSL im Power-down (CTRL1_XL = CTRL2_G = 0), Mics ohne Takt (I2S-Kanal gelöscht). Der Writer-Task schläft, sobald der Pool voll ist.
- Akkumodell `dictula_core/battery_model`: Zeit je Zustand (Sleep/Aktiv/Aufnahme/Funk/USB) × Strom aus Tabelle `BM_CURRENT_UA` (Startwerte = gerechnete Kennzahlen); USB lädt mit angenommenen 100 mA, ≥ 90 min USB am Stück = 100 %; Brownout-Reset → ≤ 5 %, „niedrig“. Gespeichert in NVS (`battery`) alle 10 min; Ausgabe in `STATUS` und `dictula status`, Kurzklick zeigt bei „niedrig“ das Muster „Akku schwach“.
- Gemessen am Gerät (2026-12-02, mit USB, per Testbefehl erzwungen): automatischer Light Sleep 29 998 von 30 000 ms bei einem einzigen Aufwachen; Wake-to-Record (Druck bis erster Audioblock) 122 ms = Mic-Start + 100 ms Einschwingen. Der Ruhestrom ist mangels µA-Messgerät **gerechnet, nicht gemessen**.
- Watchdogs: Task-WDT 5 s, Interrupt-WDT 300 ms, RTC-WDT im Bootloader; Brownout-Erkennung Stufe 4 (2,92 V, Task_27; vorher Stufe 7 = 2,51 V, unter dem Flash-Minimum von 2,7 V).

## Pinpegel im Schlaf und Brownout-Wächter (Task_27)

Umsetzung von `docs/hardware/kicad/REVIEW.md`, Abschnitt C, Punkte 2–5. Kern: `dictula_core/sleep_pins` (Pinplan), `brownout_guard`, `lsm6dsl.h`; Firmware: `main/power.c`, `dictula_hal/hal_mic.c`, `hal_imu.c`.

| Pin | Funktion | Light Sleep | Deep Sleep |
|---|---|---|---|
| GPIO21 | Flash-CS | HIGH (`gpio_sleep_sel_dis`) | HIGH, `gpio_hold_en` |
| GPIO0 | Flash-CLK | SPI-Ruhepegel LOW (`gpio_sleep_sel_dis`) | GPIO-Ausgang LOW, Hold |
| GPIO20 | Flash-MOSI | letzter SPI-Pegel, getrieben (`gpio_sleep_sel_dis`) | GPIO-Ausgang LOW, Hold |
| GPIO2 / GPIO3 | I2S SCK / WS | Ausgang LOW (`hal_mic_park`, nach jedem `hal_mic_stop` und beim Start) | LOW, Hold |

- ICS-43434: SCK und WS im Standby auf GND (Datenblatt). Vor dem Deep Sleep schaltet `hold_sleep_pins()` die Pins als einfachen GPIO-Ausgang (löst SPI/I2S vom Pad), setzt den Pegel, hält ihn und aktiviert `gpio_deep_sleep_hold_en` (GPIO20/21 sind digitale Pads). `power_early_init` setzt nach dem Wake die Pegel und löst die Holds, bevor SPI und I2S die Pins neu übernehmen.
- LSM6DSL: `hal_imu_init` setzt `PULL_UP_EN` (Bit 3) in `MASTER_CONFIG` (0x1A), damit die offenen Sensor-Hub-Pins SDx/SCx nicht floaten. Der Wert bleibt über Deep Sleep erhalten und wird bei jedem Start neu geschrieben.
- **Brownout-Wächter:** Nach einem Brownout-Reset startet die Firmware bis `power_init` normal (Akkumodell → ≤ 5 %, Mount schließt eine offene Notiz), aber `power_brownout_guard()` läuft vor `ble_init`: kein Funk, 1,5 s auf USB (SOF) warten. Mit USB normaler Start. Ohne USB: IMU aus, Flash in Deep Power-Down, Pins gehalten, Deep Sleep **nur mit Timer-Wake** (alle 5 min erneut prüfen, kein IMU-Wake). Der Zustand (`bog_state_t`, mit Prüfwert) liegt im RTC-Speicher. Nach 72 Prüfungen (6 h) folgt ein normaler Startversuch, weil Laden am Netzteil ohne Host nicht erkennbar ist (REVIEW.md C9); bricht die Spannung dann wieder ein, greift der Wächter erneut. Der Taster weckt im Schutzschlaf nicht (GPIO9 ist kein RTC-Pin). Ein Kaltstart (Akku ab/an) löscht den Wächter.
- Schutzschlaf vor `ota_confirm`: Fällt ein Brownout auf den ersten Start eines neuen Images, rollt der Bootloader beim Wake zurück (Image noch nicht bestätigt). Gewollt sicher, aber dann das Update wiederholen.
- Die Ruhestrom-Kennzahlen und `BM_CURRENT_UA` sind dadurch **nicht** geändert; erst nach der µA-Messung (`docs/test-checklist.md` 5.4) anpassen.

## Deep Sleep mit IMU-Wake (Task_10)

Research: `docs/research/Task_10-deep-sleep-imu.md`. Kern: `dictula_core/power_fsm` (Wachfenster, Fallback, 24-h-Timer), `dconfig` (Schlüssel/Bereiche), `rtc_state`; Firmware: `main/power.c`, `main/rtcmem.c`, `main/devtime.h`.

- Modus per `CONFIG_SET` (`dictula config --port COM5 set sleep_mode=DEEP_IMU`), gespeichert in NVS (`cfg1`…`cfg5`), wirkt beim nächsten Einschlafen.
- DEEP_IMU: IMU-Wake-up (12,5 Hz Low-Power, ±2 g, Latch auf INT1/GPIO5) ist auch im Wachzustand aktiv; jede Bewegung, jeder Tastendruck, Aufnahme und USB verlängern das Wachfenster (Default 60 s). Danach: Flash-CS halten, Latch quittieren (INT1 fällt erst mit dem nächsten Sample, ≥ 80 ms warten), Akkustand + `sleep_at_ms` in RTC-Speicher, Deep Sleep mit GPIO5-HIGH- und 24-h-Timer-Wake. Kein Deep Sleep mit USB.
- Über Deep Sleep bleiben `boot_id` und die Gerätezeit (`devtime_ms()` = RTC-Zeit) erhalten → Zeitanker und Aufnahme-Zeitstempel gelten weiter. Der dlog-Index (48 KB) passt nicht in 8 KB RTC-Speicher; der Mount (≈ 214 ms) läuft beim Wake neu.
- Fallback: IMU stumm oder INT1 hängt → Light Sleep mit Button-Wake bis zum nächsten Kaltstart, `STATUS.flags` Bit 0.
- Gemessen (2026-12-03): Deep-Sleep-Wake über GPIO5 nach 444 ms ausgelöst (`DEEPTEST imu`), Timer-Wake 3/3 korrekt, **Wake-to-Ready 412 ms**, Aufnahmen und Zeitstempel bleiben erhalten. Tap-Erkennung nicht umgesetzt (braucht ≥ 416 Hz, ~150 µA).

## BLE (Task_11)

`main/ble.c` (NimBLE, nur Peripheral), Policy im Kern `dictula_core/ble_policy`; GATT-Layout und Regeln in `docs/protocol.md` (Transport BLE).

- Der Bluetooth-Stack läuft nur in Fenstern (Kurzklick 60 s, nach Aufnahme 60 s, Pairing 120 s, solange USB verbunden) oder während einer Verbindung; danach `nimble_port_stop/deinit` (Controller aus, Light Sleep wieder möglich). Radio an = `syncing` in der Sleep-Policy und Aktivität für DEEP_IMU.
- Sicherheit: LE Secure Connections, Just Works, Bonds in NVS; `sm_bonding` nur bei offenem Pairing-Fenster (Dreifachklick oder `BLEPAIR`); Befehle nur von verschlüsselten, gebondeten Verbindungen, sonst Trennung. Das Gerät schickt nach dem Connect selbst einen Security-Request, damit Windows/Android sofort verschlüsseln.
- **Stolpersteine:** Keine blockierenden HCI-Befehle (`ble_hs_hci_util_*`, PHY-Wechsel) im GAP-Callback oder während einer Verbindung aus anderen Tasks – das verklemmte Host-Task und Hauptschleife. Data Length wird einmalig per `ble_gap_write_sugg_def_data_len(251, 2120)` vorgegeben; 2M-PHY nicht angefragt (Supervision Timeout mit dem Intel-Adapter des Entwicklungs-PCs).
- RAM: Der C3 hat ohne PSRAM ~200 KB Heap. Für BLE wurden der dlog-Index auf 8 B/Sektor (32 KB) gepackt, Task-Stacks verkleinert (Encoder 28 KB, Kommandotask 6 KB) und NimBLE-Puffer reduziert (Legacy-Advertising, `BT_CTRL_BLE_MAX_ACT=2`).
- Gemessen (2026-12-03, Windows-PC mit Intel-Adapter, MTU 247): `dictula pull --ble` mit Pipelining (6 READs gleichzeitig) **50,5 KB/s** (ohne Pipelining 13,4 KB/s; USB 64 KB/s); 5,25 MB identisch zu USB (gleiche CRC); Abbruch und Fortsetzen per Offset ok. Advertising-Fenster: ohne Fenster Stack aus und per Scanner unsichtbar; nach BLECLICK sichtbar; nach 66 s wieder unsichtbar, Stack aus; Heap nach Stack-Neustart unverändert (86 260 B frei).

## Firmware-Update (Task_19)

- Zwei App-Slots `ota_0`/`ota_1` (je 1,875 MB, Image derzeit ~0,8 MB), Bootloader mit `CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`. Protokoll `OTA_BEGIN/DATA/END/ABORT` (docs/protocol.md), Zustandslogik `dictula_core/ota_fsm`, SHA-256 `dictula_core/sha256` (portabel, FIPS-Vektoren), Flash `main/ota.c` über `esp_ota_*`.
- Selbsttest nach dem Start eines neuen Images: Aufnahmespeicher gemountet (inkl. Ring-Recovery) → `esp_ota_mark_app_valid_cancel_rollback`, sonst Rollback und Neustart. IMU zählt nicht (eigener Fallback, Task_10).
- USB-Empfangspuffer 4,5 KB (ein ganzer OTA-Rahmen); mit 1 KB gingen während Flash-Schreibvorgängen Bytes verloren.
- Gemessen (2026-12-03): USB 101 KB/s (820 KB in 7,9 s), BLE 16,4 KB/s sequentiell (49 s); Abbruch bei 35 % → alte Firmware läuft weiter, nächster Versuch setzt fort (4,1 s Rest); absichtlich defektes Image (Selbsttest schlägt fehl) → automatischer Rollback, im Bootlog belegt.
- Testbilder: `idf.py -B build_fw10 -DDICTULA_FW_BUILD=10 build`, defekt: `-DDICTULA_SELFTEST_FAIL=1`. `FW_BUILD` (HELLO) ist 15 (10, 11 und 13 sind nur Testbilder; ab 15 heißt `note_timeout_min` = 0 „aus“, die App zeigt den Schalter erst ab diesem Build). Nach einem bestätigten Update öffnet das Gerät 60 s Advertising.

## App (Task_12)

Flutter, nur Android, Struktur `app/lib/{ble,protocol,sync,storage,player,transcribe,export,ui}` (Ordner entstehen mit ihren Tasks).

- **Schichten:** `protocol/` (Rahmen, CRC, Nutzdaten; gegen `tests/vectors/protocol/frames.json` geprüft) → `ble/link.dart` (`ByteLink`: verbundener Bytestrom) → `ble/device_client.dart` (Anfragen über `seq` zugeordnet, mehrere gleichzeitig = Pipelining, Wiederholung nach Timeout) → `ble/device_connection.dart` (gekoppeltes Gerät halten: Startscreen erscheint nach `loadPaired()` sofort, der Connect läuft danach im Hintergrund, `HELLO` + `SET_TIME` + `STATUS` bei jedem Connect, alle 15 s neuer Versuch, solange das Gerät nicht advertised) → UI.
- **Bluetooth hinter `DictulaCentral`** (`ble/central.dart`): echte Umsetzung `UniversalBleCentral`, Tests nutzen ein simuliertes Gerät (`tests/app/test/support/`). Kopplung: `connect` → `pair` (Android-Dialog) → Services → MTU 247 → Verbindungspriorität hoch → RSP abonnieren. Fehler → `DeviceUnreachable` (advertised nicht) bzw. `PairingRejected` (Fenster zu, Gerät trennt).
- **Abhängigkeiten:** `universal_ble` (BSD-3, aktiv gepflegt, Pairing-API, Android/Windows) statt `flutter_blue_plus` (eigene Lizenz, auf pub.dev nicht als Open-Source-Lizenz erkannt); `shared_preferences` (flutter.dev, BSD) merkt sich das gekoppelte Gerät (BLE-Adresse; die Schlüssel hält Android).
- **Berechtigungen:** Android 12+ `BLUETOOTH_SCAN` (`neverForLocation`) und `BLUETOOTH_CONNECT`; bis Android 11 `ACCESS_FINE_LOCATION`.
- **Sync (Task_13):** `sync/sync_engine.dart` macht dasselbe wie `dictula pull`: LIST → READ mit 6 gleichzeitigen Anfragen in `<name>.part` (Fortsetzen ab Dateigröße) → Ogg Opus (byte-gleich zum CLI, Vektor `tests/vectors/audio/ogg_opus_ref.json`) bzw. WAV + JSON atomar speichern → erst dann COMMIT. CRC_MISMATCH → lokale Kopie löschen, nächster Sync holt neu. `sync/sync_controller.dart` startet den Sync bei jeder neuen Verbindung und auf Knopfdruck, hält die Liste und den Gerätespeicher (STATUS) für die Oberfläche.
- **Ablage:** `storage/recording_store.dart`, Dateien im App-Dokumentenordner `recordings/` (`dictula_r000007.opus` + `.json`, Felder wie CLI plus `synced_at_ms`). Keine Datenbank: die JSON-Dateien sind die Metadaten.
- **Zeit:** Geräte-Zeit (`unix_s`) wenn vorhanden; sonst schätzt `estimateStartTimes` (Aufnahme endet spätestens beim Start der nächsten bekannten bzw. beim Sync) und die Liste zeigt „Zeit geschätzt“.
- **Hintergrund:** Während eines Syncs läuft ein Android-Foreground-Service (Typ `connectedDevice`, `flutter_foreground_task`, MIT) mit Benachrichtigung „Aufnahmen werden synchronisiert“, damit Android die App nicht anhält. Hinter `BackgroundGuard`, in Tests ein Fake. `path_provider` (flutter.dev, BSD) liefert den App-Ordner.
- **Detail, Wiedergabe, Teilen, Löschen (Task_14):** `player/` mit `AudioBackend` (echt `just_audio`, MIT/Apache-2.0: nutzt auf Android ExoPlayer mit eigenem Ogg-Extractor, spielt Ogg Opus ab Android 5) und `PlayerController` (Play/Pause, Seek, ±10 s, Ende). Teilen über `share_plus` (BSD, Android-Share-Sheet, MIME `audio/ogg`). Löschen: lokal sofort, recId in `recordings/pending_discard.json` vormerken, `DISCARD` sofort bei Verbindung bzw. zu Beginn des nächsten Syncs; vorgemerkte Aufnahmen werden beim LIST übersprungen (nicht neu geholt).
- **Sync bei geschlossener App (Task_24):** Eine Flutter-Engine je Prozess (`EngineHolder.kt`, `FlutterEngineCache`): die `MainActivity` holt sie über `provideFlutterEngine` und zerstört sie nicht selbst; `main()` läuft deshalb auch ohne Oberfläche. Die Kette Sync → Erkennung → Assistent → Upload hängt am Prozess (`lib/pipeline/pipeline.dart`, von `main()` gestartet), nicht am Widget. Weckweg: Einstellung „Automatisch synchronisieren“ (`lib/wake/auto_sync.dart`, Standard aus, nur ab Android 16) ordnet das gekoppelte Gerät einmal über den Systemdialog des CompanionDeviceManagers zu (`CompanionLink.kt`) und lässt Android seine Anwesenheit beobachten (`startObservingDevicePresence`). Advertised das Gerät (Kurzklick, nach einer Aufnahme), bindet Android `DictulaCompanionService` auch bei beendetem Prozess; der meldet über den Kanal `de.dictula/wake` an `WakeCoordinator` (`lib/wake/`): verbinden (3 Versuche), Auto-Sync (Notiz bleibt offen), Kette, ohne Oberfläche danach `DeviceConnection.suspend()` und `done` (Engine wird ohne Activity freigegeben). Der Foreground Service startet aus dem Hintergrund dank `REQUEST_COMPANION_START_FOREGROUND_SERVICES_FROM_BACKGROUND`; `REQUEST_COMPANION_RUN_IN_BACKGROUND` nimmt die App von der Akku-Optimierung aus. Keine neuen Pakete. Details und Alternativen: `docs/research/Task_24-hintergrund-sync.md`.
- **Spracherkennung (Task_17):** `transcribe/` – sherpa-onnx (Apache-2.0) mit Parakeet-TDT-0.6b-v3 int8 (CC-BY-4.0), offline auf dem Handy; das Modell (670 MB) wird beim ersten Bedarf geladen (`ModelManager`, SHA-256 über `crypto`, Range-Fortsetzen; braucht `INTERNET` im Release-Manifest, Fehlergrund steht in den Einstellungen). Opus → PCM über MediaCodec (`OpusChannel.kt` an der gemeinsamen Engine, Kanal `de.dictula/opus`), 48 → 16 kHz in Dart. Ergebnis `<name>.md` mit YAML-Frontmatter (id, rec_id, recorded_at, time_estimated, duration_s, audio_file, audio_crc32, model, language, transcribed_at, asr_seconds, realtime_factor). Warteschlange nach recId, Zustand nur in Dateien (Fehlversuche in `transcribe_errors.json`, max. 3), läuft nach jedem Sync und beim App-Start im Foreground Service (gezählt, gemeinsam mit dem Sync). Details und Testorakel: `docs/research/Task_17-asr-vorrecherche.md`. Modell-URLs bei Hugging Face zeigen auf feste Commits, nicht auf `main` (dort wurde der Parakeet-Encoder am 2026-12-14 ersetzt, der Hash im Katalog passte dann nicht mehr).
- **Entrauschen vor der Erkennung (Task_28):** Schalter „Rauschen vor dem Transkript entfernen“ (`DenoiseSettings`, Standard aus) lädt DPDFNet baseline (Ceva, Apache-2.0, 8,8 MB, aus dem sherpa-onnx-Release) über den `ModelManager` und nutzt den `OfflineSpeechDenoiser` des vorhandenen sherpa-onnx (`sherpa_denoiser.dart`, keine neue Abhängigkeit). Im Isolate der Erkennung, vor dem Zerlegen in Segmente: nur wenn der geschätzte SNR unter 10 dB liegt (`denoise.dart`, 10./90. Perzentil der 20-ms-Rahmenleistung), mit 12 dB Dämpfungsgrenze, in 60-s-Blöcken mit 2 s Vorlauf. Volle Entrauschung verschlechterte die Wortfehlerrate in der Messung deutlich; ruhige Aufnahmen bleiben deshalb unberührt. Fällt das Modell aus, läuft die Erkennung mit dem Original. Die Audiodatei und der Upload bleiben unverändert. Details, Messwerte und Alternativen (GTCRN, VoxLock): `docs/research/Task_28-entrauschen.md`.
- **Modellwahl (Task_22):** `transcribe/asr_models.dart` (`AsrModels`) kennt den Katalog `asrCatalog` (Parakeet v3 als Standard und Canary-180M-Flash) und merkt sich das aktive Modell in SharedPreferences (`asr_model`). Laden und Löschen laufen je Modell, während des Downloads ist der Foreground Service an, und Netzabbrüche werden bis zu fünfmal mit Range fortgesetzt. `modelConfigFor` setzt die sherpa-Konfiguration je `AsrKind`. Den Screen „Spracherkennung“ öffnet man über Zahnrad → Spracherkennung. Details: `docs/research/Task_22-asr-modellwahl.md`.
- **KI-Assistent (Task_23):** `assistant/`. `AssistantRunner` bearbeitet transkribierte Aufnahmen und setzt über `LibraryController.applySuggestion` einen Titel und einen Ordner. `LlamaAssistant` nutzt `llamadart` (MIT, llama.cpp, fertige Binaries über den Build-Hook, nur `llama_cpp` gebündelt) mit Qwen3.5 2B oder 0.8B (GGUF, Apache-2.0) und erzwingt die Antwort per JSON-Schema mit Ordner-Enum. Die Modellwahl läuft wie bei der Spracherkennung über `AsrModels` mit `prefsKey: 'llm_model'`, die Dateien liegen in `models/llm/`. Reihenfolge: Transkription (Warteschlange leer), dann Assistent, dann Upload (`holdBack`). Einstellungen: Zahnrad → KI-Assistent (automatischer Titel, automatisch sortieren, „Jetzt bearbeiten“). Details: `docs/research/Task_23-ki-assistent.md`.
- **Upload (Task_18):** `upload/` – direkter Upload nach Cloudflare R2 über die S3-API mit bucket-begrenztem Token (ADR `docs/adr/0001-r2-upload.md`), SigV4 selbst implementiert. Zugang nur im Android Keystore (`flutter_secure_storage`, BSD). Je Aufnahme `.md` + Audio unter `inbox/JJJJ/MM/`, Schlüssel einmal festgelegt und in `<name>.upload.json` gemerkt (idempotent). Läuft nach jeder fertigen Transkription und beim Start. Einrichtung: `docs/cloud-setup.md`; Gegenstück für die Claude-Routine: `uv run dictula r2 …` (`tools/dictula_cli/r2.py`, Prompt `pipeline/routine.md`).
- **Gerät & Energie (Task_16):** `settings/device_settings.dart` liest/setzt CONFIG 1–5 mit denselben Grenzen wie die Firmware (`clampConfig`), zeigt Firmware/Speicher/Akku, merkt sich den zuletzt gelesenen Stand (SharedPreferences) für die Anzeige ohne Verbindung, `BATTERY_FULL` und `UNPAIR` (Protokoll 0x0A/0x0B). Screen `ui/settings/device_settings_screen.dart` (Einstellungen → „Gerät & Energie“).
- **Ordner und Titel (Task_21):** `storage/library.dart`. `LibraryController` speichert in `library.json` im App-Ordner, getrennt von `recordings/`, die Ordner mit Name, Zweck und optionaler Anweisung an Claude sowie je Aufnahme Ordner und Titel. Manuelle Wahl hat Vorrang vor Vorschlägen des Assistenten. Beim Upload kommen `title`, `folder` und `ai_instruction` ins Frontmatter der hochgeladenen `.md`, die lokale Datei bleibt unverändert. Wird eine schon hochgeladene Aufnahme in einen Ordner mit Anweisung verschoben, schickt `UploadQueue.resend` sie unter `<schlüssel>_<n>` erneut in die Inbox, damit die Routine sie wieder verarbeitet. Mehrfachauswahl, Teilen, Löschen und Verschieben gibt es im Startscreen.
- **Firmware-Update in der App (Task_19):** `settings/firmware_update.dart` + `ui/settings/firmware_update_tile.dart` im Screen „Gerät & Energie“: Datei wählen (`file_picker`, MIT), `DeviceClient.ota`, Neustart abwarten, Build-Nummer vergleichen (gleiche Nummer = Rollback).
- **Release:** GitHub Actions `.github/workflows/app-release.yml` baut bei Tag `v*` signierte APKs (split per ABI) und legt ein GitHub-Release an; Signatur über Umgebungsvariablen bzw. `android/key.properties`, sonst Debug-Schlüssel. Details: `docs/release.md`.
- **Theme:** `ui/theme/tokens.g.dart` wird von `tools/scripts/gen_design_tokens.py` aus `docs/design/tokens.json` erzeugt (nie von Hand ändern), `ui/theme/theme.dart` baut daraus ColorScheme, TextTheme (Roboto), Komponenten-Themes und `DictulaColors` (Statusfarben).

## Bedienung und LED-Muster

Umgesetzt in `dictula_core/button_fsm` und `dictula_core/led_pattern` (Task_04); die Konstanten im Header sind maßgeblich.

| Zeitkonstante | Wert | Bedeutung |
|---|---|---|
| Entprellen | 25 ms | Rohpegel muss so lange stabil sein; Ereigniszeit = Zeit der Rohflanke |
| Kurzklick | Druckdauer < 300 ms | → Status-Muster (ab Task_11 auch BLE-Advertising) |
| Haltezeit | 1000 ms (500–2000, in der App einstellbar) | → Aufnahme startet; Audio ab Druckzeitpunkt (Pre-Roll) |
| Mindestlänge | Druckdauer < 1000 ms → verwerfen | relevant nur bei Haltezeit < 1 s |
| Nachlauf | 250 ms nach dem Loslassen | Ende des letzten Wortes wird noch aufgenommen |

| Zustand | Übergang | Ereignis |
|---|---|---|
| IDLE | Druck entprellt | `ARM` → ARMED |
| ARMED | gehalten ≥ Haltezeit | `RECORD_START` → RECORDING |
| ARMED | losgelassen, < 300 ms | `SHORT_CLICK` → IDLE |
| ARMED | losgelassen, sonst | `CANCEL` → IDLE |
| RECORDING | losgelassen | → FINALIZE |
| FINALIZE | 250 ms vorbei | `RECORD_STOP` bzw. `DISCARD` → IDLE; ein Druck während FINALIZE zählt erst nach erneutem Loslassen |

### Notizen aus Segmenten (Task_26)

Umgesetzt in `dictula_core/note_fsm` (Logik), `main/notes.c` (threadsicher, schreibt die Abschlussmarke), `dlog` (Format, `docs/flash-format.md`) und `dictula_core/beep` (Ton).

| Ereignis | Wirkung |
|---|---|
| Segment gespeichert (`RECORD_STOP`) | keine Notiz offen → neue Notiz (`note_id` = `rec_id`); sonst an die offene Notiz anhängen. LED „Segment“ |
| Aufnahme beginnt bei offener Notiz | Capture legt 150 ms Piepton (880 Hz, 10 ms Ein-/Ausblenden, ~−15 dBFS) vor das Audio |
| Kurzklick (auch erster Klick eines Dreifachklicks) oder Abbruch (Druck 300 ms … Hold-Schwelle) | offene Notiz abschließen, LED „Gespeichert“ statt „Status OK“; Advertising wie immer (Abbruch: Fenster nur, wenn eine Notiz geschlossen wurde). Wird das letzte Segment noch geschrieben (Tipp direkt nach dem Loslassen), gehört es noch zur Notiz; geschlossen wird nach dem Speichern (`note_request_close`/`note_segment_done`). Der Tipp schneidet ein noch laufendes Segment nicht mehr ab (`recorder_cancel` verwirft nur den Pre-Roll). |
| `NOTE_CLOSE` (manueller Sync am Handy, `dictula pull`) | offene Notiz abschließen; `BUSY`, solange ein Segment läuft |
| Druck (`ARM`) | Zeitfenster neu starten |
| `note_timeout_min` ohne Aktivität, außer bei 0 = aus (Hauptschleife, Light Sleep weckt spätestens nach 60 s) | abschließen, 60 s Advertising |
| USB angesteckt, Speicher voll | abschließen, 60 s Advertising |
| Neustart, Deep Sleep (= Neustart), OTA | beim Mount abschließen |

Segmente der offenen Notiz fehlen in LIST (das Handy holt nur fertige Notizen); STATUS-Bit 3 zeigt „Notiz offen“.

| Muster | Art | LED-Folge |
|---|---|---|
| Armed | Schleife | grün 20 ms / aus 180 ms |
| Aufnahme | Schleife | rot 40 ms / aus 960 ms |
| Gespeichert | einmal | grün 300 ms (Notiz abgeschlossen) |
| Segment | einmal | grün 60 ms (Segment gespeichert, Notiz bleibt offen; Task_26) |
| Verworfen | einmal | rot 80 – 120 – 80 ms |
| Status OK (Kurzklick) | einmal | grün 80 – 120 – 80 ms |
| Speicher voll | einmal | rot 3 × 100 ms |
| Akku schwach | einmal | rot 2 × 50 ms |
| Advertising | Schleife, nur solange das Pairing-Fenster offen ist (Task_12) | grün 20 ms / aus 1980 ms |
| Sync | Schleife | grün 40 ms / aus 460 ms |
| Fehler | einmal | rot+grün 3 × 500 ms |

Schleifenmuster bleiben unter 10 % Einschaltdauer (Test `test_every_pattern_has_low_duty_cycle`), weil Dauerlicht ~4 mA kostet.

## Hardware V2: Board-Unterstützung (Task_35)

Eine Firmware, zwei Boards. Kconfig `DICTULA_BOARD` folgt dem Ziel: `esp32c3` → V1, `esp32c6` → V2; im Code `HAL_HW_V2` aus `hal_pins.h`. V1 bleibt der Standard-Build (`build/`), V2 baut nach `build_v2/` mit eigener `sdkconfig.v2` (Befehl in `docs/testing.md`). `sdkconfig.defaults.esp32c6` setzt den 32-kHz-Quarz, BLE-Light-Sleep und `ESP_PHY_MAC_BB_PD` (auf dem C6 Pflicht für BLE im Light Sleep). Pins und Begründungen: `docs/hardware/v2/README.md`.

- **MCU bleibt ESP32-C6** (Nutzerfrage 2026-12-15 „MCU frei wählen“): nRF52840/nRF5340 schlafen mit ~2–3 µA besser, aber Lader, Regler und Teiler ziehen schon ~10 µA, und der Wechsel hieße Zephyr statt ESP-IDF, also Firmware neu. ESP32-S3 ist größer und schläft nicht besser. Mit dem C6 bleiben `dictula_core`, NimBLE, Opus und das Protokoll gleich.
- **Mikrofone:** zwei PDM-Mikrofone an einer Leitung (L/R), I2S-PDM-RX roh mit 768 kHz Takt (Option 1,536 MHz), Dezimierung in Software (`pdm_decim`, Kern, host-getestet; Theorie in `docs/research/Task_35-pdm-dezimierung.md`). Ausgabe wie der V1-I2S-Pfad (`int32`, 24 bit links ausgerichtet, 16 kHz), sodass `audio_dsp` und Codec unverändert bleiben. Bitreihenfolge per Kconfig `DICTULA_PDM_LSB_FIRST` umschaltbar (Inbetriebnahme).
- **Akku messbar:** Teiler 1 M/1 M an GPIO3 (ADC1 Kanal 3, `adc_oneshot` mit Kalibrierung), alle 5 s; `batt_meter` (Kern) glättet, rechnet über eine LiPo-Ruhespannungskurve in Prozent, entprellt STAT2 (lädt) 2 s und schaltet unter 3,45 V ab (Deep Sleep, Daten gesichert). Am USB wird der Wert eingefroren und nach Ladeende 100 %. STATUS-Bit 4 meldet „lädt“. Die V1-Schätzung aus der Nutzungszeit und „Akku ist voll“ entfallen auf V2.
- **Deep Sleep:** Standard auf V2 (`sleep_mode` = 1). Der Taster (LP-GPIO2, interner Pull-up) weckt per EXT1; keine IMU. Schlafpins: `sleep_pins_deep_v2()` (SD stromlos, PDM-Takt LOW, Daten mit Pulldown, LED aus). Gerechnet ~17 µA, ~10 Monate Standby.
- **RGB-LED:** LEDC Timer 0, 4 kHz, 10 bit, invertiert (gemeinsame Anode). V1 ignoriert Blau.
- **Vibrationsmotor:** LEDC Timer 1, 25 kHz (unhörbar für die Mikrofone), Tastgrad 3,0 V / V_SYS. Muster und Regeln in `haptic` (Kern): gesperrt, solange die Mikrofone laufen (`hal_mic_active()`), damit kein Brummen in die Aufnahme gerät. Weil die Mikrofone schon beim Halten (Vorlauf) starten, gibt es keinen Start-Puls; Rückmeldung nach dem Loslassen (gespeichert, verworfen, Abschnitt, Fehler).
- **Opus:** Bitrate über CONFIG-Schlüssel 7 (16/24/32 kbps), Standard V1 16, V2 24 (E7).
- **Speicher (Task_36):** SD-NAND im SPI-Modus (`hal_sd`, `sdspi_host` mit 20 MHz, CS 18, CLK 19, MOSI 20, MISO 21) mit Flash-Format 3 (`sdlog` im Kern, `docs/flash-format.md`, Theorie `docs/research/Task_36-sd-nand-log.md`): strikter Ring aus 64-KB-Segmenten, Status-Blöcke A/B statt Bitmarken, Checkpoint A/B, Schreiben in Schüben zu 8 Blöcken. `main/rlog.h` wählt je Board `dlog` oder `sdlog` mit gleicher Schnittstelle; Recorder, Sync und Notizen sind boardfrei. Der Lastschalter schaltet das SD-NAND beim ersten Zugriff ein und nach 10 s ohne Zugriff (`storage_idle` aus der Hauptschleife) sowie vor dem Deep Sleep (`storage_power_off`) aus. RAM-Index für 512 nicht synchronisierte Aufnahmen (~14 KB). STATUS zählt auf V2 Segmente à 64 KB.
- **Neue IDF-Komponenten:** `esp_driver_ledc` (PWM für RGB-LED und Motor), `esp_adc` (Akkuspannung), `esp_driver_sdspi` und `sdmmc` (SD-NAND, Task_36); alle gehören zu ESP-IDF, keine Fremdabhängigkeit.

## Kennzahlen (200 mAh, 85 % nutzbar)

| Zustand | Strom | Laufzeit |
|---|---|---|
| Aufnahme | ~25 mA | ~6,8 h (Speicher begrenzt bei ~2,2 h) |
| LIGHT_BUTTON Standby | ~215 µA | ~33 Tage |
| DEEP_IMU, liegt still | ~96 µA | ~74 Tage |
| DEEP_IMU, 8 h/Tag getragen | ~136 µA | ~52 Tage |
| BLE-Sync 1 h Audio (~7,6 MB) | ~40 mA | ~2–3 min |

Die Ruhestromwerte sind gerechnet. Laut Elektronik-Review (`docs/hardware/kicad/REVIEW.md`, C1) fehlen darin vermutlich ~33 µA durch den internen LR-Pulldown des rechten Mikrofons (LR an 3V3): dann ~248 µA (~29 Tage) bzw. ~129 µA (~64 Tage). Erst nach einer µA-Messung am Gerät anpassen.

## Monorepo

```
firmware/          ESP-IDF: main/, components/{dictula_core,dictula_hal,audio,transport_ble,transport_usb,transport_wifi,ota}, test_host/, test_hil/
app/               Flutter (Android)
.github/workflows/ app-release.yml (signierte APKs, GitHub-Release)
tools/dictula_cli/ Python: pull, dump-pcm, flash-inspect, ota, bench (Referenz-Client bis die App steht)
docs/hardware/     schematic.png, kicad/ (rekonstruiertes KiCad-Projekt), mechanics/ (STLs, ScanRuler), Bring-up-Checkliste, Strommessungen
docs/              architecture.md, protocol.md, flash-format.md, adr/
```

## Umsetzung

Arbeitspakete und Reihenfolge stehen ausschließlich in der Roadmap: `Roadmap/README.md` und `Roadmap/Tasks/`.

---
Pflege: Bei Änderungen an Stack, Architektur, Pinout-Nutzung oder Kennzahlen diese Datei sofort aktualisieren.
