# Research Task_10: Deep Sleep mit IMU-Wake (LSM6DSL, ESP32-C3)

> Wann lesen: bevor du den Modus DEEP_IMU, die IMU-Konfiguration, die Wake-Logik oder den Zustand über Deep-Sleep-Zyklen änderst.

## 1. LSM6DSL: Wake-up auf INT1 im Low-Power-Modus

Quellen: [AN5040 Rev 3](https://mil.ufl.edu/4744/docs/uPAD/LSM6DSL%20(Accel,%20Gyro)%20Application%20Notes.pdf) (ST, „always-on 3D accelerometer and 3D gyroscope“), [Datenblatt DocID028475](https://www.st.com/resource/en/datasheet/lsm6dsl.pdf) §9.

| Register | Adresse | Wert | Bedeutung |
|---|---|---|---|
| CTRL3_C | 0x12 | 0x44 | BDU + IF_INC, INT aktiv HIGH, Push-Pull |
| CTRL2_G | 0x11 | 0x00 | Gyro aus |
| CTRL6_C | 0x15 | 0x10 | XL_HM_MODE = 1: Low-Power statt High-Performance |
| WAKE_UP_DUR | 0x5C | 0x00 / 0x20 / 0x40 | WAKE_DUR = 0/1/2 Samples (1 LSB = 1/ODR) |
| WAKE_UP_THS | 0x5B | WK_THS (6 Bit) | 1 LSB = FS/64 = 31,25 mg bei ±2 g |
| TAP_CFG | 0x58 | 0x81 | INTERRUPTS_ENABLE, Slope-Filter, **LIR** (Latch) |
| CTRL1_XL | 0x10 | 0x70 → 4 ms → 0x10 | erst 833 Hz (unterdrückt den falschen ersten Interrupt des Slope-Filters, AN5040 S. 38), dann 12,5 Hz, ±2 g |
| WAKE_UP_SRC | 0x1B (lesen) | – | quittiert den Latch, Bit 3 = WU_IA |
| MD1_CFG | 0x5E | 0x20 | INT1_WU: Wake-up auf INT1 |

- INT1 ist per Default aktiv HIGH, Push-Pull; mit LIR bleibt der Pegel HIGH, bis WAKE_UP_SRC gelesen wird (AN5040 §5.3). Deshalb muss der Latch vor `esp_deep_sleep_start()` gelesen werden, sonst wacht der C3 sofort wieder auf.
- Slope-Filter: der Wert ist die halbe Differenz zweier Samples; 62,5 mg Schwelle ⇒ 125 mg Sprung zwischen Samples.
- **Strom** (nur Beschleunigungssensor, 1,8 V, typ.; AN5040 Tab. 7): 12,5 Hz LP 9 µA, 26 Hz LP 14 µA, Power-down 3 µA.
- **Tap** braucht laut AN5040 §5.5 416/833 Hz (~150 µA, High-Performance) – bei 12,5/26 Hz ist das minimale Shock-Fenster 4/ODR ≥ 154 ms und Tap unzuverlässig. **Abweichung vom Plan:** In Task_10 nur Bewegungs-Wake; `imu_wake_source` ist reserviert (0 = Bewegung).

### Schwellen (drei Stufen)

Keine Herstellerangabe für „hochnehmen vs. Rucksack“; Startwerte, im Alltag mit dem Nutzer abzustimmen:

| Stufe | WK_THS | Schwelle | WAKE_DUR |
|---|---|---|---|
| 0 = empfindlich | 2 | 62,5 mg | 0 |
| 1 = mittel (Default) | 5 | 156 mg | 1 Sample |
| 2 = unempfindlich | 10 | 312 mg | 2 Samples |

Fehl-Wakes kosten nur ein Wachfenster im Light Sleep (Default 60 s).

## 2. ESP32-C3 Deep Sleep (ESP-IDF v6.1.1)

Quellen: [Sleep Modes](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/system/sleep_modes.html), [Migration 6.0](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/migration-guides/release-6.x/6.0/system.html), [GPIO](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html), [Datenblatt C3](https://documentation.espressif.com/esp32-c3_datasheet_en.pdf).

- Wake aus Deep Sleep nur über GPIO0–5. `esp_deep_sleep_enable_gpio_wakeup()` gibt es in v6 nicht mehr → `esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(BIT64(5), ESP_GPIO_WAKEUP_GPIO_HIGH)`. Wake-Grund über `esp_sleep_get_wakeup_causes()` (Bitmaske).
- Deep-Sleep-Wake ist ein Reboot (`esp_reset_reason() == ESP_RST_DEEPSLEEP`). RTC-FAST-Speicher 8 KB bleibt erhalten (`RTC_DATA_ATTR`/`RTC_NOINIT_ATTR`).
- GPIO6–21 sind im Deep Sleep hochohmig. LEDs (aktiv LOW) sind dann ohnehin aus; Flash-CS (GPIO21) per `gpio_hold_en` + `gpio_deep_sleep_hold_en()` auf HIGH halten. Nach dem Wake vor `gpio_hold_dis()` den Pegel neu setzen.
- Strom C3 Deep Sleep 5 µA typ., Light Sleep 130 µA typ.
- Strapping: SPI-Boot braucht GPIO9 = 1 (interner Pull-up) – der Button darf beim Wake nicht gedrückt sein (sonst Download-Modus; bereits bekannte Eigenheit).
- Boot schneller: `CONFIG_BOOTLOADER_SKIP_VALIDATE_IN_DEEP_SLEEP`, weniger Bootloader-Log. Offizielle Wake-to-`app_main`-Zahlen gibt es nicht → messen.
- GPIO4–7 sind JTAG-Pads, aber JTAG läuft über USB-Serial-JTAG, solange `DIS_USB_JTAG` nicht gebrannt ist → keine Kollision mit I2S/I2C/INT1.

## 3. Gewählter Ansatz

1. **Power-State-Machine im Kern** (`dictula_core/power_fsm`): Modus LIGHT_BUTTON oder DEEP_IMU; im DEEP_IMU-Modus ein Wachfenster (Default 60 s, 15 s … 10 min), das jede Aktivität (Button, Aufnahme, Bewegung, USB) verlängert; danach Deep Sleep, sofern IMU ok und INT1 nicht dauerhaft aktiv (sonst Fallback LIGHT_BUTTON, Flag in STATUS). Sicherheits-Timer-Wake nach 24 h.
2. **Zustand über Deep Sleep:** `boot_id` bleibt gleich und die Gerätezeit läuft über die RTC weiter (`esp_rtc_get_time_us`), damit Zeitanker und Aufnahme-Zeitstempel gültig bleiben. Akkumodell im RTC-Speicher (mit CRC). **Abweichung vom Plan:** Der dlog-Index (48 KB) passt nicht in 8 KB RTC-Speicher; stattdessen läuft der Mount (191 ms) nach dem Wake, während der Pre-Roll bereits in den 16-KB-Puffer (8 s) läuft.
3. **IMU-Treiber** nach Tabelle in Abschnitt 1, Latch vor dem Einschlafen quittieren.
4. **Konfiguration** über CONFIG_GET/SET: neue Schlüssel in `docs/protocol.md` (+ Vektoren).

## 4. Testorakel

| Orakel | Herkunft |
|---|---|
| WK_THS-Register = 2 / 5 / 10, WAKE_DUR = 0 / 1 / 2 je Stufe; Schwelle in mg = WK_THS × 31,25 | Abschnitt 1 |
| Wachfenster: Deep Sleep frühestens `awake_window_s` nach der letzten Aktivität, nie bei Aufnahme/USB | Abschnitt 3 |
| IMU stumm oder INT1 bei Einschlafwunsch dauerhaft HIGH → kein Deep Sleep, Fallback-Flag | Abschnitt 3 |
| RTC-Zustand mit falscher CRC/Magic → wie Kaltstart (neue boot_id) | Abschnitt 3 |
| Gerät: IMU-Selbsttest (CTRL5_C ST_XL) erzeugt einen Beschleunigungssprung ≥ 90 mg → WU-Interrupt → GPIO5 HIGH; Deep Sleep mit gesetztem Latch wacht sofort mit Grund GPIO auf | Datenblatt Selbsttest, AN5040 §5.3 |
