# Elektronik-Review Dictula „Diktiergerät V3“ (KiCad-Rekonstruktion)

> Wann lesen: vor einer Platinenrevision, vor Änderungen an Energiesparen, Brownout, Strap-Pins oder Ladeanzeige, und wenn Ruhestrom-Kennzahlen nicht zur Messung passen.

Stand 2026-12-05, Task_25. Unabhängiges Review (Subagent, Modell Fable 5.2) von `tools/scripts/kicad_build.py`, `../schematic.png`, Schaltplan und Platine in diesem Ordner, Firmware (`firmware/main/power.c`, `sdkconfig`) und den Datenblättern (ESP32-C3-MINI-1 v2.2, ICS-43434 DS-000069 v1.2, LSM6DSL, TP4054). **Die Hardware ist final:** Teil B ist nur für eine spätere Revision V4 gedacht, Teil C sind Hinweise für Firmware und Betrieb (Punkte 2–5 in Task_27 umgesetzt).

## Zusammenfassung

Die Netzliste stimmt Pin für Pin mit `schematic.png` und den Datenblättern überein (ESP32-C3-MINI-1, ICS-43434, LSM6DSL, W25Q128JVSIQ, TP4054, AP2112K/ME6211, USB-C 16P). ERC und Schaltplan-Parität sind sauber. Es gab einen echten Rekonstruktionsfehler: Die Eck-GND-Pads des Moduls hatten kein Netz (A1, behoben).

Die wichtigsten Befunde am Original-Design:

- **Ruhestrom zu niedrig angesetzt.** Der LR-Pin des ICS-43434 hat einen internen 100-kΩ-Pulldown. Bei U5 (LR = 3V3) fließen dadurch dauerhaft etwa 33 µA, die im gerechneten Budget fehlen.
- **LSM6DSL SDx/SCx offen,** obwohl das Datenblatt „an VDDIO oder GND“ verlangt. Das lässt sich per Firmware entschärfen.
- **Fehlende Schutz- und Messfunktionen:** kein Tiefentladeschutz bzw. UVLO, keine Akkumessung, kein USB-ESD-Schutz.
- **Strap-Pins undefiniert.**
- **Brownout-Schwelle zu tief:** 2,51 V liegt unter den Mindestspannungen von Modul und Flash.
- **R9 unbekannt.** Der Wert bestimmt den Ladestrom und ist damit sicherheitsrelevant.

## A) Fehler in der Rekonstruktion

| Nr | Ref/Netz | Befund | Stand |
|---|---|---|---|
| A1 | U1 Pads 50–53 | Die vier Eckpads (0,7 × 0,7 mm) hatten kein Netz. Laut Datenblatt (Tab. 3-1) sind die Pads 36–53 GND. | **Behoben:** Im Footprint heißen die Eckpads jetzt „49“ (GND). Test `test_every_copper_pad_has_a_net`. |
| A2 | R9 (PROG) | 10 k ist eine Annahme (I = 1000 V / R → 100 mA). Ein „Standardwert“ von 2 k ergäbe 500 mA, also 2,5 C für die 200-mAh-Zelle. | Im Feld `Note` und in der BOM als Annahme markiert. **Am Board ablesen oder messen:** U6 Pin 5 ↔ GND, stromlos. |
| A3 | U7 | Der Plan zeigt AP2112K-3.3, der Kommentar nennt ME6211C33. Das Pinout ist gleich, Iq (55 bzw. ~40 µA) und Dropout unterscheiden sich. | Als „nicht verifiziert“ markiert; Aufdruck am Board ablesen. |
| A4 | C1, C3–C11 | Die Werte sind Annahmen, aber plausibel und datenblattkonform. | In der BOM als „Wert angenommen“ gekennzeichnet. |
| A5 | J2 | Der Stiftleisten-Footprint statt einzelner Lötpads bringt Silk und 3D-Modell einer Stiftleiste mit. Die Lage ist eine Annahme. | Netze sind korrekt. Ein eigener Lötpad-Footprint ist optional. |
| A6 | C1, C6, C10 | Der 100 nF lag 4,4 mm vom Modul-Pin 3 entfernt, C10 4,5 mm von der VDD von U5. | **Behoben:** C6 sitzt direkt an Pin 3, C1 daneben; C10 liegt zwischen J2 und U5 neben VDD (J2 dafür 1,8 mm nach +y, R2/R3 senkrecht). Test `test_decoupling_caps_sit_at_their_supply_pins`. |
| A7 | DRC | `min_hole_clearance` steht wegen der USB-Zapfen auf 0,15 mm. Dazu kommen Silk-Warnungen durch Referenztexte. | Rein kosmetisch, nur Warnungen. |

Die Regelzone `GND_unter_Modul` überdeckt auch den Antennenteil. Dort gewinnt die Keepout-Zone des Footprints (kein Kupfer), und das ist so gewollt.

## B) Empfehlungen für Revision V4

| Nr | Prio | Befund | Vorschlag |
|---|---|---|---|
| B1 | hoch | Kein Tiefentladeschutz bzw. UVLO. LDO-EN hängt fest an BAT. | Falls die Zelle keine PCM hat: DW01A + FS8205A auf der Platine. Dazu ein Spannungswächter (~3,0–3,1 V, < 1 µA) auf LDO-EN. |
| B2 | hoch | Der Mikrofon-Ruhestrom ist nicht abschaltbar: 2 × 12 µA plus 33 µA über den LR-Pulldown von U5. | Mic-VDD (inkl. LR von U5) über einen Lastschalter oder direkt aus einem GPIO speisen (RC 47 Ω + 1 µF). Spart ~57 µA. |
| B3 | hoch | Kein USB-ESD- oder VBUS-Schutz. 10 µF Keramik liegen direkt an VBUS. | USBLC6-2SC6 direkt an J1. Optional eine VBUS-TVS oder 1 Ω/Ferrit vor C3. |
| B4 | hoch | Der LDO-Ruhestrom (55 bzw. ~40 µA) ist der größte Einzelposten. | Pinkompatiblen Low-Iq-LDO einsetzen, z. B. XC6220B331MR-G (~8 µA; Pinout vorher prüfen). |
| B5 | hoch | Keine Akkuspannungsmessung, kein Lade- oder VBUS-Status. | Teiler 2 × 1 MΩ + 100 nF an einen ADC1-Pin oder Fuel-Gauge MAX17048 (I2C). CHRG mit Pullup und VBUS-Teiler an einen GPIO bzw. IO-Expander. |
| B6 | mittel | Strap-Pins: GPIO2 floatet, GPIO8 liegt nur über LED + 330 Ω bei ~1,7–2,0 V (< VIH). | I2C auf GPIO2/GPIO8 legen; die 4,7-k-Pullups definieren dann beide Straps. I2S-SCK und die grüne LED auf GPIO6/7. |
| B7 | mittel | Flash-/CS an GPIO21 (U0TXD) hat keinen Pullup. Das ROM gibt bei jedem Reset Bootmeldungen auf /CS aus. | 10 k Pullup an /CS, 100 k Pulldown an CLK. Besser: Flash nicht auf GPIO20/21 legen. |
| B8 | mittel | LSM6DSL SDx/SCx (Pins 2, 3) sind offen, und ein 100 nF versorgt VDD und VDDIO gemeinsam. | Pins 2/3 an GND, je 100 nF an VDD und VDDIO. |
| B9 | mittel | Die USB-C-Buchse sitzt ~1,2 mm vor der Antenne, D+/D− und VBUS laufen daran vorbei. | Modul drehen (Antenne an die freie Kante) oder USB auf die andere Seite. Freiraum unter und um die Antenne. |
| B10 | mittel | Kein Power-Path: Der Lader sieht die Systemlast und terminiert nie. | Lader mit Power-Path (z. B. BQ25180, mit Ship-Mode und UVLO) oder P-FET + Schottky. |
| B11 | mittel | Kein Reset- oder Recovery-Zugang, keine Testpunkte. | Testpads für EN, GPIO9, 3V3, BAT, VBUS, GND und PROG. Dazu 10 k + 100 nF an GPIO9. |
| B12 | mittel | Alle 15 GPIOs sind belegt. | I2C-IO-Expander (TCA6408A) oder ESP32-C6-MINI-1 (gleiches Land Pattern). |
| B13 | niedrig | Kein Verpolschutz am Akku. | P-FET in BAT+ oder ein verpolsicherer Stecker. |
| B14 | niedrig | Die Akkupads liegen weit entfernt von Lader und LDO (nur in der Rekonstruktion). | BAT-Pads neben U6/U7, breite BAT/3V3-Bahnen. |
| B15 | niedrig | Kein Bulk-Kondensator an 3V3, keine Fiducials, kein LED-Fenster. | 22 µF am Modul-Pin 3, 3 Fiducials, LED-Lichtleiter. |
| B16 | niedrig | Das Schallloch hat mit 0,5 mm das Datenblatt-Minimum. | Auf 0,8 mm vergrößern, den GND-Ring geschlossen lassen. |

## C) Hinweise für Firmware und Betrieb

Punkte 2–5 sind seit Task_27 in der Firmware umgesetzt (`docs/architecture.md`, Abschnitt „Pinpegel im Schlaf und Brownout-Wächter“); die Prüfung am Gerät steht in `docs/test-checklist.md` 5.8–5.14. Punkt 1 wartet auf die µA-Messung.

1. **Ruhestrom-Budget:** Die bisherigen 96 bzw. 215 µA sind genau die Summe ohne den LR-Pulldown von U5. Mit ihm ergeben sich gerechnet ~129 µA (DEEP_IMU) bzw. ~248 µA (LIGHT_BUTTON), also ~64 statt 74 bzw. ~29 statt 33 Tage. Das ist am Board zu bestätigen (µA-Messung), bevor `BM_CURRENT_UA` und die Kennzahlen in `docs/architecture.md` geändert werden.
2. **I2S-Pins im Schlaf:** Laut Datenblatt sollen SCK und WS im Standby auf GND liegen. GPIO2/3 deshalb nach dem Löschen des I2S-Kanals als Ausgang LOW setzen und mit `gpio_hold_en` halten (beides RTC-Pads).
3. **Flash-Pins im Schlaf:** CS wird schon gehalten. Zusätzlich CLK (GPIO0) und MOSI (GPIO20) definieren.
4. **LSM6DSL:** Beim Init das Bit `PULL_UP_EN` in `MASTER_CONFIG` (0x1A) setzen. Das aktiviert interne Pullups an den offenen Pins SDx/SCx.
5. **Brownout:** `CONFIG_ESP_BROWNOUT_DET_LVL_SEL_7` entspricht 2,51 V und liegt unter dem Modul-Minimum (3,0 V) und dem Flash-Minimum (2,7 V). Empfehlung: Stufe 4 (2,92 V). Nach einem Brownout-Reset ohne Funk in den Deep Sleep, bis USB erkannt wird.
6. **LDO-Dropout:** Ab ~3,2–3,3 V Zellspannung fällt 3V3 bei Funkspitzen unter 3,0 V. Das kostet wenig Kapazität, ist aber der Grund für B1 und C5.
7. **ROM-Ausgabe auf Flash-/CS:** Das ROM schreibt bei jedem Reset auf GPIO21. Ohne CLK ist das für den Flash harmlos. Die eFuse `UART_PRINT_CONTROL` könnte das abschalten, ist aber irreversibel und nur nach bewusster Entscheidung zu setzen.
8. **Straps am Ist-Gerät:** Ist der Taster bei einem echten Chip-Reset gedrückt (Power-on nach leerem Akku), landet das Gerät im Download-Modus ohne Timeout. Ausweg ist nur ein EN-Reset an C11. Ein Brownout-Software-Reset liest die Straps nicht neu ein; das bitte testen.
9. **Laden:** Mit 10 k fließen 100 mA. Das wache System zieht 20–40 mA davon ab, die volle Ladung dauert also eher ~3 h als die im Akkumodell angenommenen 90 min. Laden am Netzteil ohne Host erkennt die Firmware nicht.
10. **LEDs:** 330 Ω ergeben ~3,5–4 mA. Im Sleep sind die Pins hochohmig, es gibt keinen Leckpfad.
11. **Mikrofon-Modus:** BCLK 1,024 MHz bei 16 kHz liegt im Low-Power-Fenster des ICS-43434 (230 µA je Mikrofon, SNR 64 dBA). Die 100 ms Einschwingen passen (Daten kommen nach 32 ms).

## D) Geprüft und in Ordnung

- ESP32-C3-MINI-1: Pinout (Tab. 3-1), Land Pattern (identisch mit C6-MINI-1, Abb. 11-1) und Antennenrichtung (−x, wie im Scan).
- ICS-43434: Pinout und Footprint, Schallloch über den Gehäuseschlitzen, Stereo an einer SD-Leitung mit 100 k Pulldown wie im Datenblatt.
- LSM6DSL: SA0 = GND (0x6A), CS = 3V3 (I2C), INT1 an GPIO5 (RTC-Pad), Pins 10/11 offen.
- W25Q128JVSIQ: Pinout, /WP und /HOLD an 3V3, 208-mil-Footprint.
- TP4054 und AP2112K/ME6211: Pinout; LDO-EN an BAT ist zulässig.
- USB-C: CC1/CC2 einzeln mit 5,1 k, D+/D− doppelt verbunden, Schirm an GND.
- LEDs aktiv LOW, EN-RC 10 k / 1 µF, I2C-Pullups 4,7 k.

## Nur am echten Board prüfbar

1. R9 ablesen oder messen (sicherheitsrelevant, falls < 5 k).
2. Hat die Zelle eine Schutzplatine (PCM)?
3. LDO-Typ am Aufdruck, Kondensatorwerte.
4. Ruhestrom in beiden Sleep-Modi messen; Gegenprobe zum LR-Pulldown.
5. GPIO8-Pegel bei gehaltenem EN-Reset, Download per Taster.
6. Power-on und Brownout bei gedrücktem Taster.
7. Verhalten bei 3,0–3,4 V am BAT-Eingang (Labornetzteil).
8. Ladeende: 4,20 V nach > 3 h USB; terminiert der Ladevorgang am Netzteil?
9. Lage der J2-Pads und der passiven Bauteile am Original.
10. BLE-Reichweite (RSSI bei 1, 3 und 5 m).

## Quellen

- ESP32-C3-MINI-1 Datenblatt v2.2: https://documentation.espressif.com/esp32-c3-mini-1_datasheet_en.pdf
- ICS-43434 DS-000069 v1.2: https://cdn.sparkfun.com/assets/a/9/c/9/1/DS-000069-ICS-43434-v1.2.pdf
- LSM6DSL: https://www.st.com/resource/en/datasheet/lsm6dsl.pdf
- TP4054: https://mm.digikey.com/Volume0/opasdata/d220001/medias/docus/6128/TP4054-5272.pdf
- ESP-IDF v6.1.1: `components/esp_hw_support/power_supply/port/esp32c3/Kconfig.power`
- Nicht nachgeschlagen (vor Verwendung prüfen): AP2112K-/ME6211-Kennwerte, XC6220-Pinout, TCA6408A, MAX17048, LCSC-Nummern.
