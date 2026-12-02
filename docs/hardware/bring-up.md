# Bring-up-Protokoll

> Wann lesen: wenn du wissen willst, welche Peripherie am echten Board nachweislich funktioniert und wie das geprüft wurde.

## 2026-12-02 – Task_03 (Selbsttest in `firmware/main/main.c`, ESP-IDF v6.1.1)

Board am USB des Entwicklungs-PCs (COM5, USB-Serial-JTAG VID 303A/PID 1001). Flashen mit `idf.py -p COM5 flash` funktioniert ohne manuelles BOOT-Halten (Auto-Reset über USB-Serial-JTAG).

| Prüfung | Ergebnis | Beleg |
|---|---|---|
| Boot, Konsole über USB-Serial-JTAG | OK | `rst:0x15 (USB_UART_CHIP_RESET)`, Log lesbar |
| CRC32 des Kerns auf dem Target | OK | `crc32("123456789")=cbf43926` |
| LSM6DSL WHO_AM_I (I2C 0x6A, SDA 6, SCL 7, 400 kHz) | OK | `who_am_i=0x6a` |
| W25Q128 JEDEC-ID (SPI2, CS 21, CLK 0, MOSI 20, MISO 1, 20 MHz) | OK | `jedec=ef 40 18` (W25Q128JV-IQ/JQ) |
| LED rot / grün einzeln und gemeinsam | Ablauf im Log OK, **Sichtprüfung durch den Nutzer offen** | Log `LED: rot an … beide aus` |
| Button GPIO9 | Ruhepegel OK; **Drücken durch den Nutzer offen** | Log `BUTTON start=losgelassen` |

Für die Sichtprüfung: Nach einem Reset leuchtet rot 0,7 s, dann grün 0,7 s, dann beide 0,7 s. Danach leuchtet grün, solange der Button gedrückt ist (ab Task_04 ersetzt durch die Bedienlogik).

---
Pflege: Jede Bring-up- oder Messsitzung hier mit Datum, Firmware-Stand und Ergebnis ergänzen.
