# Inbetriebnahme Hardware V2 (Task_37)

> Wann lesen: wenn die bestellten V2-Platinen da sind und in Betrieb genommen werden, oder wenn du wissen willst, was an V2 nachweislich funktioniert. Vorbild: `../bring-up.md` (V1). Ergebnisse unten mit Datum, Firmware-Stand und Befund eintragen.

Reihenfolge: Jede Stufe erst, wenn die vorige ohne Befund ist. Bei einem Befund anhalten, Foto/Messwert notieren, nicht „weiterprobieren“ (Gefahr für Akku und SD-NAND).

**Werkzeug:** Multimeter (µA-Bereich), USB-Kabel mit Strommessung oder USB-Messadapter, Labornetzteil mit Strombegrenzung (3,7 V, 100 mA) statt Akku für die ersten Stufen, Lupe. Testpads (Front, unbestückt): TP1 3V3, TP2 GND, TP3 SYS, TP4 VBUS, TP5 EN, TP6 BOOT, TP7 TX, TP8 PDM_CLK, TP9 PDM_DAT, TP10 MR.

## Stufe 1: Sichtprüfung (ohne Strom)

| # | Prüfung | Erwartung |
|---|---|---|
| 1.1 | 0402-Teile unter der Lupe, vor allem um LED und Teiler | kein Tombstoning (Review H12), keine Lötbrücken |
| 1.2 | Mikrofonlöcher (0,8 mm) | frei, kein Lötstopplack oder Flussmittel im Port |
| 1.3 | Widerstand TP3 (SYS) → TP2 (GND) und TP1 (3V3) → TP2 | jeweils > 10 kΩ (kein Kurzschluss) |
| 1.4 | R13 unbestückt, R12 bestückt | Stereo auf einer Datenleitung (Option K1 nicht aktiv) |

## Stufe 2: Versorgung (Netzteil an den Akku-Pads, 3,7 V, 100 mA Grenze)

| # | Prüfung | Erwartung |
|---|---|---|
| 2.1 | Strom direkt nach dem Einschalten | < 60 mA Spitze, dann je nach Firmware; ohne Firmware (ROM wartet) ~20–30 mA |
| 2.2 | TP1 3V3 | 3,25–3,35 V |
| 2.3 | TP3 SYS | ≈ Netzteilspannung |
| 2.4 | USB anstecken: TP4 VBUS, TP3 SYS | VBUS ≈ 5 V; SYS bleibt stabil |
| 2.5 | Netzteil auf 2,9 V senken | Lader trennt (BUVLO 3,0 V): Strom am Netzteil fällt fast auf 0 |

## Stufe 3: Flashen und Konsole (nur USB, danach mit Netzteil)

| # | Prüfung | Befehl / Erwartung |
|---|---|---|
| 3.1 | Gerät erscheint als USB-Serial-JTAG (VID 303A) | Geräte-Manager: neuer COM-Port; sonst TP6 BOOT beim Einstecken an GND |
| 3.2 | V2-Firmware flashen | `cd firmware; ..\tools\scripts\idf.ps1 -B build_v2 -D SDKCONFIG=sdkconfig.v2 -p COMx flash` |
| 3.3 | Startlog mitschneiden | `serial_capture.py COMx 8 --reset` wie in `docs/testing.md` (7.1): kein Reset-Loop, kein Brownout |
| 3.4 | HELLO meldet V2 | `uv run dictula status --port COMx` → „Hardware V2“ |

## Stufe 4: Peripherie einzeln

Die Firmware-Prüfungen stehen ausführlich in `docs/test-checklist.md`, Abschnitt 7; hier die Reihenfolge.

| # | Teil | Prüfung (Checkliste) | Risiko |
|---|---|---|---|
| 4.1 | SD-NAND | 7.11: `hal_sd: SD-NAND an`, `MOUNT ok`, ~61 400 Segmente | Lastschalter, Pull-ups |
| 4.2 | Akkumessung | 7.5: `status` gegen Multimeter an TP3, Abweichung ≤ 3 % | Teiler 1 M/1 M |
| 4.3 | Laden | 7.6: USB an → STATUS „lädt“, LED; Ladestrom ~64 mA am Netzteil-Messgerät negativ | BQ25185 STAT |
| 4.4 | RGB-LED | 7.10 | Vorwiderstände |
| 4.5 | Taster | kurz/lang drücken, weckt aus Deep Sleep | LP-GPIO2 |
| 4.6 | Mikrofone | 7.2–7.4: `uv run dictula dump-pcm --port COMx --seconds 10 --out v2.wav`, beide Kanäle getrennt anreiben | **K1** Stereo-PDM, Bitreihenfolge `DICTULA_PDM_LSB_FIRST` |
| 4.7 | Motor | 7.8–7.9 | **K7** Motor → Mikrofon |
| 4.8 | BLE | Kopplung mit der App, Sync von 3 Aufnahmen, Reichweite durch zwei Wände | **K3** Antenne (Review R2) |

## Stufe 5: Aufnahme, Speicher, Stromausfall

| # | Prüfung | Erwartung |
|---|---|---|
| 5.1 | 7.12 Aufnahme und Sync über USB und App | vollständig, ohne Lücken |
| 5.2 | 7.13 Aufnahmebeginn nach abgeschaltetem SD-NAND | erstes Wort vollständig |
| 5.3 | 7.14 Stromausfall 20× während der Aufnahme | jedes Mal `DLOGSTAT … OK` (**K2** MLC) |
| 5.4 | HIL-Lauf | `$env:DICTULA_HIL_PORT='COMx'; uv run pytest tests/hil -m hil` (vorher 1–3 Aufnahmen machen): alle grün |

## Stufe 6: Strom und Laufzeit (mit echtem Akku, Gerät im Gehäuse)

| # | Prüfung | Erwartung (gerechnet, `README.md` Energie) |
|---|---|---|
| 6.1 | 7.7 Deep Sleep, SD-NAND aus (7.15) | ~17 µA |
| 6.2 | Light Sleep mit BLE (`sleep_mode` 0) | Wert notieren |
| 6.3 | Aufnahme | Wert notieren (ohne Motor, LED aus) |
| 6.4 | Lagermodus: TP10 MR mit USB > 10 s an GND, dann USB ab | ~3 µA, Aufwachen nur mit USB |

Gemessene Werte ersetzen die gerechneten in `README.md` (Abschnitt Energie und Laufzeit, Kennzeichen „gemessen“).

## Stufe 7: Gehäuse V3

`docs/test-checklist.md` Abschnitt 6: Passprobe, Tasterzunge (`taster_luft`), Dichtringe, LED-Fenster, Mikrofonöffnungen fluchten mit den Platinenlöchern.

## Befunde für eine Revision

Hier sammeln (Datum, Stufe, Befund, Vorschlag). Eine neue Platinenrevision ist ein eigener Task.

## Protokoll

_Noch keine Platine in Betrieb genommen (Stand 2026-12-16)._

---
Pflege: Jede Sitzung mit Datum, Firmware-Stand (`git describe`) und Ergebnis ergänzen.
