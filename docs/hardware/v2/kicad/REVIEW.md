# Schaltplan-Review Hardware V2 (Task_32)

Stand 2026-12-15. Unabhängiges Review des Schaltplans `dictula_v2.kicad_sch`. Geprüft wurden die Netzliste (`kicad-cli sch export netlist`, deckungsgleich mit `PARTS` in `tools/scripts/kicad_build_v2.py`), die Projekt-Footprints in `DictulaV2.pretty/`, die EasyEDA-Rohdaten in `build/easyeda/*.json` und die Datenblätter: BQ25185 SLUSF65B, ESP32-C6 v1.6, ESP32-C6-MINI-1 v1.5, IM73D122V01 v1.00, CSNP32GCR01-BOW V1.0, MK SD-NAND als Referenz für die SD-Zeitvorgaben, XL-1615RGBC-RF und Z3OC1T8219731. ERC: 0 Meldungen (`build/erc.json`).

## Zusammenfassung

Ich habe **keinen Verdrahtungsfehler** gefunden. Jedes Bauteil hat im Symbol dieselben Pinnummern wie im Footprint und in den EasyEDA-Daten, und alle Netze stimmen mit der Pintabelle in `../README.md` überein. Lader, LDO, Straps, USB-C und Mikrofone sind nach Datenblatt richtig beschaltet.

Offen sind vier **Risiken**, die man vor dem Layout klären sollte:

- **R1:** Die Einschaltrampe des SD-NAND liegt mit etwa 50–100 µs an der unteren Grenze von 0,1 ms.
- **R2:** Beim Ausschalten fehlt ein definierter Entladepfad für SD_VCC.
- **R3:** Der Motor ist für 2,7 V ausgelegt (Bereich 2,3–3,2 V), liegt aber an SYS mit bis zu 4,5 V.
- **R4:** Ein möglicher interner Pull-up am MTDI-Strap (GPIO5) könnte den Motor-FET im Reset gegen den 100-k-Pulldown einschalten. Die Pin-Tabelle des Datenblatts ist im Text nicht eindeutig.

Dazu kommen Hinweise zu Doku, Firmware und Fertigung. Ein Doku-Fehler ist darunter: GPIO15 hat **keinen** internen Pull-up.

## Befunde

| ID | Schwere | Befund | Beleg | Empfehlung |
|---|---|---|---|---|
| R1 | Risiko | **Anstiegszeit SD_VCC zu kurz.** Gate-RC: C13 10 nF gegen R15 ∥ R14 ≈ 9,1 kΩ ergibt τ ≈ 91 µs. Das Gate läuft von 3,3 V auf 0,3 V. Den Schwellbereich des AO3401A (Vgs etwa −1 … −2 V) durchläuft es in etwa 40–100 µs (U), so schnell steigt also auch SD_VCC. Einschaltstrom ≈ 4,8 µF · 3,3 V / 60 µs ≈ 0,25 A aus dem 3V3-Zweig (U), mit Einbruch an ESP32 und Mikrofonen. | SD-Zeitvorgaben (MK-Datenblatt Abschn. 8.2.2, SD-Standard): Rampe 0,5 V → VDD ≥ 0,1 ms und ≤ 35 ms; Research Task_29 Abschn. Speicher | C13 auf 100 nF erhöhen: τ ≈ 0,9 ms, Rampe ~0,5–1 ms, Einschaltstrom ≈ 20–30 mA. Alternativ C14 auf 2,2 µF senken (Datenblatt CSNP32 Abschn. 6 empfiehlt 2,2 µF). Rampe am Gerät messen. |
| R2 | Risiko | **SD_VCC entlädt nach dem Abschalten nur langsam.** Bei Q1 aus fließt die Ladung von C14/C15 (4,8 µF) nur über den Ruhestrom des NAND und über R16–R19 in die LOW gesetzten MCU-Leitungen ab: ca. 47 kΩ/4 → τ ≈ 56 ms, unter 0,5 V erst nach ≥ 100 ms (U). Sind die Leitungen hochohmig, fließt fast nichts ab. Ein sauberer Power-Cycle zum Zurücksetzen eines hängenden NAND ist dann nicht sicher. | MK-Datenblatt 8.2.1/8.2.3: vor dem Wiedereinschalten VDD < 0,5 V für ≥ 1 ms | Entweder Entladewiderstand SD_VCC → GND, z. B. 10–22 kΩ (kostet 150–330 µA nur im eingeschalteten Zustand), oder Firmware-Regel: Leitungen LOW, ≥ 200 ms warten, SD_VCC über einen ADC-fähigen Pin prüfen (nicht vorhanden). Ich empfehle den Widerstand. |
| R3 | Risiko | **Motor-Nennspannung 2,7 V, Betriebsbereich DC 2,3–3,2 V**, aber an SYS: 3,0–4,2 V aus dem Akku, 4,5 V mit USB. Bei Dauer-EIN (Firmware-Fehler, PWM nicht gestartet) läuft er mit bis zu 167 % der Nennspannung. Blockierstrom 95 mA max bei 2,7 V, also ~160 mA bei 4,5 V. | Motor-Datenblatt Abschn. 3-1, 3-5, Seite 13 („RATED VOLTAGE 2.7V, STALL CURRENT 95mA“) | Die PWM-Lösung ist vertretbar (README-Regel Tastgrad 2,7 V / V_SYS). Zusätzlich: PWM ≥ 20 kHz, damit kein hörbarer Ton auf den Mikrofonen landet; Anlaufimpuls ≥ 2,3 V mittel; die Firmware begrenzt die EIN-Zeit. Optional einen Vorwiderstand vorsehen (0402, 0 Ω bestückt), um ihn später anpassen zu können. |
| R4 | Risiko | **MTDI (GPIO5, MOTOR_EN) im Reset.** Laut Datenblatt hängt bei einem JTAG-Pin „IE & WPU“ von EFUSE_DIS_PAD_JTAG ab (Default 0 = Pull-up 45 kΩ an). Wenn das für MTDI gilt, teilen 45 k (intern hoch) und R24 100 k (Pulldown) die Gate-Spannung auf ≈ 2,3 V, und der AO3400A (Vth 0,65–1,45 V) schaltet den Motor während Reset und Boot ein. Die Zuordnung der Fußnote in Tabelle 2-2 ist im Text verschoben; nach meiner Lesart gilt sie für MTMS (GPIO4), MTDI hat nur „IE“. | ESP32-C6 Datenblatt Tab. 2-1/2-2, Fußnote 5; Tab. 3-1 (MTDI „Floating“). **Am Gerät/Datenblatt prüfen** | Im Original-PDF nachsehen. Steht dort ein WPU an MTDI: R24 auf 10 kΩ (dann ≈ 0,6 V, noch knapp) oder MOTOR_EN auf einen Pin ohne Pull im Reset legen. Beim Bring-up mit dem Oszilloskop am Gate (MOT_G) während EN-Flanke messen. |
| H1 | Hinweis (Doku-Fehler) | README-Pintabelle und `kicad_build_v2.py` sagen „GPIO15 intern hoch“. Das Datenblatt sagt das Gegenteil: GPIO15 hat **keine** internen Pulls. Funktional unkritisch, weil GPIO15 nur bei gebranntem EFUSE_JTAG_SEL_ENABLE ausgewertet wird (Default 0 = „Ignored“). Mit Option K1 (R13) hängt dort der hochohmige Datenausgang von MK2. | ESP32-C6 Datenblatt Abschn. 3.4, Tab. 3-7 | Doku korrigieren. In der Firmware-Doku festhalten: EFUSE_JTAG_SEL_ENABLE nie brennen. |
| H2 | Hinweis | Mikrofon-Entkopplung: Das Datenblatt widerspricht sich selbst. Fußnote 4 verlangt „1 µF … close to VDD pad … best SNR“, Abschn. 3.5 nennt 100 nF als typisch. Verbaut sind 100 nF je Mikrofon. 3V3 trägt außerdem die Funk-Stromspitzen des ESP32. | IM73D122V01 Tab. 4 Fußnote 4; Abschn. 3.5 | 1 µF (0402, Basic) je Mikrofon, oder 1 µF + 100 nF. Wichtig ist die Tonqualität (R3). Optional 10–22 Ω vor die Mikrofon-Versorgung als RC-Filter. |
| H3 | Hinweis | PDM-Leitungen ohne Abschluss. Das Datenblatt erlaubt ~100 Ω RTERM gegen Klingeln. Für MK2 gibt es R12; MK1 hängt direkt an PDM_DAT. | IM73D122V01 Abschn. 3.5 | Optional 0-Ω-Platz in Reihe zu MK1-DATA und PDM_CLK (bei Bedarf 33–100 Ω). |
| H4 | Hinweis | SD_CLK ohne Serienwiderstand. Die Referenzdesigns nennen RCLK 0–120 Ω (MK: empfohlen 22 Ω). | CSNP32 Abschn. 6; MK Abschn. 11 Note 4 | 22 Ω (0402) nahe am Modul in SD_CLK, auch gegen Abstrahlung zu den Mikrofonen. |
| H5 | Hinweis | Rückspeisung in SD_VCC: Laut Pin-Tabelle (Tab. 2-2, Textversatz) haben die SDIO-Pins GPIO18–21 **im Reset** einen 45-kΩ-WPU, danach nur IE. Während Reset und Boot speisen sie bei ausgeschaltetem SD_VCC über WPU + R16–R18 (≈ 92 kΩ) ca. 35 µA je Leitung ein. Das ist kurz und unkritisch. Dauerhaft gilt die Firmware-Regel (Leitungen LOW/hochohmig, interne Pulls aus). | ESP32-C6 Tab. 2-2; CSNP32/MK 8.2.3 („DAT, CMD, CLK … driven to logical 0“) | Firmware-Regel um „interne Pull-ups an GPIO18–21 abschalten“ ergänzen und SD_VCC im Schlaf am Gerät messen (Soll < 0,1 V). |
| H6 | Hinweis | Ruhestrom-Fallen durch die Pad-Konfiguration: GPIO3 (Teiler 1 M/1 M) darf keinen internen Pull-up haben (45 k gegen 500 kΩ Thevenin = falscher Messwert und ~30 µA). GPIO7 (PDM_DAT) floatet, solange die Mikrofone ohne Takt sind (Datenblatt: DATA im Standby hochohmig). | ESP32-C6 Tab. 2-2 (WPU nach Reset an LP-Pins), IM73D122 Tab. 4 Fußnote 5 | Firmware: Pulls an GPIO3 aus, GPIO7 im Schlaf mit Pulldown. Schlafstrom am Gerät messen. |
| H7 | Hinweis | Ruhestrom-Budget: Das README rechnet im Light Sleep mit ~35 µA für den C6 (aus der Research). Die Low-Power-Tabelle des Datenblatts ist im Text nicht eindeutig (Light-Sleep 180 µA bzw. 35 µA, Deep-Sleep 7 µA). Rest: BQ25185 4 µA am Akku, RT9080 2 µA, Teiler 2,1 µA bei 4,2 V, Mikrofone ohne Takt ~1 µA je Stück (Research, Tab. 6 im Text unklar), Q1-Leckstrom vernachlässigbar, STAT-Pull-ups 0 (offen) ohne USB. | ESP32-C6 Tab. 5-11; BQ25185 Abschn. 1 („4 µA in battery-only mode“) | Standby-Laufzeit erst nach Messung zusagen (**am Gerät prüfen**). |
| H8 | Hinweis | Unterspannung: Der RT9080 hat 0,31 V Dropout bei 600 mA (Research). Bei 3,3 V Zellspannung und WLAN-Sendespitzen sinkt 3V3 auf ≈ 3,0 V, die Untergrenze des ESP32. Der BQ25185 trennt den Akku erst bei VBUVLO = 3,0 V. | BQ25185 Abschn. 5.5 (VBUVLO 3 V), 6.3.7.2 | Firmware: Aufnahme/Upload ab ~3,45 V (SYS) beenden, unter ~3,35 V in Deep Sleep. Brownout-Schwelle passend setzen. |
| H9 | Hinweis | LED-Ströme bei 3,3 V Anode (U): rot (3,3−1,9)/470 ≈ 3 mA, grün (3,3−2,7)/330 ≈ 1,8 mA, blau (3,3−2,7)/200 ≈ 3 mA. Grün/Blau-Vf laut Datenblatt 2,6–3,4 V bei 20 mA. Die Helligkeit von Grün und Blau schwankt deshalb stark mit Exemplar und 3V3 (Dropout, H8). Absolute Grenzen (20 mA) werden sicher eingehalten. | XL-1615RGBC-RF Datenblatt S. 3 (VF, IF) | Farbmischung im Bring-up per PWM abgleichen. Bei zu schwachem Blau R22 auf 100 Ω senken. |
| H10 | Hinweis | CE fest an GND: Ein Sicherheitstimer-Fehler (360 min) oder ein latch-off-Fehler lässt sich nur durch Ab- und Anstecken von USB löschen. STAT1 LOW + STAT2 LOW = nicht behebbarer Fehler. | BQ25185 Abschn. 6.3.7.7, Tab. 6-2 | So lassen. Die App/Firmware zeigt bei STAT1 LOW „USB neu einstecken“ an. |
| H11 | Hinweis | Ohne Akku (nur USB) wechselt STAT2 ständig zwischen HIGH und LOW, STAT1 bleibt stabil. | BQ25185 Abschn. 6.3.10 | Firmware: CHG_STAT entprellen (z. B. > 2 s stabil), Wechselmuster als „kein Akku“ deuten. |
| H12 | Hinweis | Tabelle 6-1 (ILIM/VSET) ist im Textauszug verwürfelt. Rekonstruiert: 18 kΩ steht in der 4,2-V-Gruppe (24 k/18 k/13 k) mit ILIM500. Das passt zu README und Schaltplan, und VBATREG ≤ 4,3 V bedeutet SYS fest 4,5 V (Abschn. 6.3.5). R6 braucht 1 % Toleranz (Nachbarwerte 24 k/13 k, reichlich Abstand). | BQ25185 Tab. 6-1, Abschn. 6.3.5 | Im Original-PDF einmal gegenlesen (**Datenblatt prüfen**). Toleranz von C25810 bei der Bestellung bestätigen. |
| H13 | Hinweis | ESD nur an D+/D−. CC1/CC2 laufen ungeschützt über 5,1 kΩ an GND, der Schirm hängt direkt an GND. Für ein Handgerät üblich. | – | Optional ESD-Diode an CC (z. B. Doppeldiode) oder ein Schirm-RC (1 MΩ ∥ 4,7 nF). Nicht zwingend. |
| H14 | Hinweis | Akku-Lötpads BT1/BT2 ohne Verpolschutz. BAT verträgt laut Abs. Max. nur −0,3 V, ein verpolter Akku zerstört den BQ25185. | BQ25185 Abschn. 5.1 | Polarität groß im Bestückungsdruck kennzeichnen. Optional ein JST-SH-Stecker statt Lötpads, wenn die Höhe es zulässt. |
| H15 | Hinweis | Taster EVPAKE31A: Die EasyEDA-Pins heißen 1 „A“, 3 „A'“, 2 „2“, 4/5 „4/5“ (durchkontaktierte Haltelöcher). Geschaltet sind A/A' = BTN und 2/4/5 = GND. Nicht verifiziert ist, dass Pin 2 der Gegenkontakt B ist und die Pins 4/5 nur Halte- oder Rahmenkontakte. Wäre Pin 2 intern mit A verbunden, läge BTN dauerhaft an GND. | `build/easyeda/C569760.json`; Panasonic-Datenblatt nicht im Textbestand | **Am Datenblatt prüfen** (Panasonic EVPAK, Anschlussbild). |
| H16 | Hinweis | SD-NAND Pad 9 (Mittelpad) ist offen. Das Datenblatt CSNP32 nennt nur die Pins 1–8, EasyEDA nennt Pad 9 „NC“. | CSNP32 Abschn. 2.1; C5440134.json | Offen lassen ist zulässig. Optional für die Lötstabilität an GND legen, falls der Hersteller das erlaubt (**Datenblatt prüfen**). |
| H17 | Hinweis | Fertigung: Der Motor ist SMD, das Reflow-Profil im Datenblatt nennt 245 °C Spitze für 5 s. Bei beidseitiger Bestückung fährt die Seite mit dem Motor eventuell zweimal durch den Ofen. | Motor-Datenblatt Abschn. 5 (2) | Bei JLCPCB nachfragen bzw. den Motor auf die zuletzt gelötete Seite legen (Task_33). |
| H18 | Hinweis | Die LCSC-Nummern der Passiven (z. B. C96446 10 µF/25 V 0603, C25810 18 k 0603, C23733 4,7 µF) konnte ich offline nicht gegen den JLCPCB-Bestand prüfen (lokale Teile-Datenbank fehlt). Spannungsfestigkeit von C14 (SD_VCC) und C1 sowie Toleranz von R5/R6 (1 %) mit prüfen. | – | Vor der Bestellung (Task_37) im BOM-Tool von JLCPCB gegenprüfen. R13 ist als DNP markiert: beim BOM-Export (Task_33) darauf achten, dass DNP-Teile und Testpads nicht in BOM/CPL landen. |
| H19 | Hinweis | ISET: ICHG = 300 AΩ / 4,7 kΩ = 64 mA. Das RC am ISET-Pin verlangt das Datenblatt erst unter 50 mA. | BQ25185 Abschn. 6.1.1.4 | Bei späterer Absenkung unter 50 mA 50 pF parallel vorsehen. |

## Bestandene Prüfungen

**Pinbelegung Symbol = Footprint = EasyEDA (Pad-Nummern und Pinnamen aus `result.dataStr.shape` „P~“ und `packageDetail` „PAD~“):**

- U1 ESP32-C6-MINI-1: Netzliste U1.5=IO2 … U1.31=TXD0 stimmt mit dem EasyEDA-Symbol (C5736265) und der Modul-Pinliste überein. Das KiCad-Footprint hat die Pads 1–53, EP = 49 (mehrfach), wie EasyEDA. NC-Pins 4, 7, 21, 32–35 sind offen.
- U3 BQ25185 (C19725033): 1 SYS, 2 BAT, 3 STAT2, 4 CE#, 5 GND, 6 TS/MR, 7 ILIM/VSET, 8 ISET, 9 STAT1, 10 IN, 11 EP. Stimmt mit Tab. 4-1 überein.
- U4 RT9080 (C841192): 1 VIN, 2 GND, 3 EN, 4 NC, 5 VOUT.
- U2 USBLC6-2P6 (C15999): 1/6 I/O1 = D+, 3/4 I/O2 = D−, 2 GND, 5 VBUS.
- J1 USB-C 16P (C2906289): A6/B6 D+, A7/B7 D−, A5 CC1, B5 CC2, A4B9/B4A9 VBUS, A1B12/B1A12 GND, 4 Schirm-Pads „0“ an GND, SBU offen.
- MK1/MK2 IM73D122 (C5563886): 1 DATA, 2 VDD, 3 CLOCK, 4 LR, 5 GND (Tab. 9). Schallloch NPTH 0,8 mm in der Mitte des GND-Rings, wie Abschn. 5 empfiehlt (Ø 0,8 mm).
- U5 CSNP32GCR01 (C5440134): 1 DAT2 (RSV), 2 CS/DAT3, 3 SCLK, 4 VSS, 5 DI/CMD, 6 DO/DAT0, 7 DAT1 (RSV), 8 VCC. Stimmt mit Abschn. 2.1 überein, SPI-Zuordnung richtig. Das SLC-Ausweichteil MKDV4GIL (C26159626) hat dieselbe Belegung der Pins 1–8.
- Q1 AO3401A / Q2 AO3400A (C15127/C20917): 1 G, 2 S, 3 D. P-FET mit Source an 3V3 und Drain an SD_VCC (Bodydiode sperrt in Richtung 3V3 → SD_VCC). N-FET mit Source an GND.
- D2 1N5819WS (C191023): 1 K an SYS, 2 A an MOT_N. Die Freilaufrichtung stimmt.
- D1 XL-1615RGBC (C965840): 2 COM+ an 3V3, 1 R−, 3 G−, 4 B− (laut EasyEDA; die Pinzeichnung im Datenblatt ist als Text nicht lesbar).
- M1 (C2894731): 1 „+“ an SYS, 2 „−“ an MOT_N, 3 EP (mechanisch) offen.
- Y1 SC-32S (C97606): Pads 1/2 an GPIO0/GPIO1 (XTAL_32K_P/N, Datenblatt C6 Tab. 2-6).

**Straps und MCU:**

- GPIO9: 10 k hoch, SPI-Boot. BOOT-Testpad an GND ergibt Download-Modus (Tab. 3-3).
- GPIO8 (STAT1): Im SPI-Boot „Any value“. Für den Download-Modus muss er HIGH sein: R9 zieht hoch, STAT1 geht nur bei Laderfehler mit USB auf LOW (Tab. 6-2), und im Akku-Betrieb sind die Status-Pins inaktiv. Die ROM-Ausgabe ist mit Default-eFuse unabhängig von GPIO8 (Tab. 3-5).
- MTMS/MTDI: wirken nur auf die SDIO-Flanken (Tab. 3-4), hier irrelevant.
- GPIO15: wird bei Default-eFuse ignoriert (Tab. 3-7, siehe H1).
- GPIO2 ist kein Strap und ein LP-GPIO (weckt aus Deep Sleep).
- GPIO3 = ADC1_CH3.
- USB-Serial-JTAG an GPIO12 (D−) und GPIO13 (D+).
- EN: 10 kΩ / 1 µF, wie im Modul-Datenblatt Abschn. 9 empfohlen; Testpad vorhanden.
- 32-kHz-Quarz: CL 12,5 pF. 2 × 18 pF ergeben in Reihe 9 pF, mit 2–5 pF Streukapazität also ≈ 11–14 pF. Passt; Feinabgleich im Bring-up wie notiert.
- LED-Pins (GPIO22/23/17) und UART-TX: im Reset hochohmig oder mit Pull-up, die LED bleibt also aus. GPIO17 (U0RXD) als LED-Pin ist nach dem Boot frei.

**Lader BQ25185:**

- IN mit 10 µF/25 V (≥ 1 µF gefordert).
- SYS mit 10 µF/25 V 0603 (≥ 10 µF, ≥ 1 µF nach DC-Bias gefordert).
- BAT mit 1 µF (≥ 1 µF gefordert).
- Ladestrom 64 mA = 0,43 C, Abschaltung bei 10 % (6,4 mA), Vorladung 20 %. Die volle Ladung (~3 h) bleibt innerhalb des Sicherheitstimers von 360 min.
- 18 kΩ an ILIM/VSET ergibt 4,2 V und 500 mA (H12); SYS ist mit USB fest 4,5 V.
- TS/MR: 10 kΩ an GND genau wie in Abschn. 6.3.9.1 („If the TS function is not required, connect a 10k resistor“). Mit ITSMR 38 µA ergibt das 0,38 V, zwischen VHOT 0,115 V und VCOLD 1,0 V.
- Lagermodus über das MR-Testpad (≥ 10 s an GND mit USB, dann USB ab), Aufwecken nur durch USB (Abschn. 6.3.8). Stimmt mit dem README überein.
- CE fest LOW bedeutet „Laden frei“ (Tab. 4-1: active-low).
- STAT1/STAT2 sind offene Drains mit 10 k an 3,3 V (erlaubt: 1–20 k, max. 5 V).
- Betriebsfälle: nur USB → SYS 4,5 V, Gerät läuft, STAT2 wechselt ständig (H11). Nur Akku → SYS = BAT, Abschaltung bei 3,0 V (BUVLO), 4 µA Eigenverbrauch. Beides → Power-Path, Laden endet trotz Systemlast.

**Versorgung:**

- RT9080: EN an VIN (immer an), VIN ≤ 5,5 V bei SYS ≤ 4,5 V, 10 µF + 100 nF am Ausgang und 1 µF am Eingang.
- Teiler 1 M/1 M + 100 nF: 2,1 µA, maximal 2,25 V am ADC.
- Lastschalter-Ansteuerung: Bei GPIO14 LOW liegt das Gate auf 0,3 V (Vgs ≈ −3,0 V, AO3401A voll leitend). Im Reset und Deep Sleep hält R14 das Gate hoch, der Schalter ist also aus. C13 zwischen 3V3 und Gate hält den FET auch beim Hochlaufen von 3V3 aus. Nur die Rampe ist zu kurz (R1).
- Pull-ups am SD-NAND hängen am geschalteten SD_VCC (richtig, keine Dauerlast).
- Die LED-Anode an 3V3 kann nicht rückspeisen: Die Anode ist mit dem MCU-Rail stromlos.

**Audio, Speicher, Motor:**

- PDM: gemeinsamer Takt, MK1 LR=GND (Daten an fallender Flanke), MK2 LR=VDD (steigende Flanke), gemäß Tab. 8.
- VDD 3,3 V liegt im Bereich 1,62–3,6 V.
- Option K1 (R13 DNP, R12 0 Ω) ist schlüssig.
- SD-NAND: Pull-ups 47 k an CS, DI, DO, DAT1/DAT2 (Datenblatt: 10–100 k an allen DAT- und CMD-Leitungen). 4,7 µF + 100 nF an VCC (≥ 2,2 µF empfohlen). VCC 3,3 V liegt im Bereich 2,7–3,6 V.
- Motor: Low-Side-N-FET mit 100 Ω Gate-Widerstand und 100 k Pulldown. Die Diode leitet in die richtige Richtung. AO3400A und 1N5819WS (1 A) sind für ≤ 160 mA reichlich bemessen.

**USB-C und Fertigung:**

- CC1/CC2 je 5,1 kΩ an GND (Sink, Rd).
- ESD-Baustein an D+/D− und VBUS.
- Der BQ25185 verträgt am Eingang 25 V; für USB-Spannungsspitzen ist kein zusätzlicher TVS nötig.
- Jedes BOM-Teil hat eine LCSC-Nummer.
- Testpads und Akku-Pads sind `in_bom no` (14 Symbole). R13 ist als DNP markiert.
- ERC: 0 Meldungen.

## Umsetzung (Task_32, 2026-12-15)

| Befund | Umsetzung |
|---|---|
| R1 SD-Rampe zu schnell | C13 = 100 nF: Gate-RC 1 ms (Test `test_sd_supply_ramps_slowly_and_is_discharged`) |
| R2 keine Entladung von SD_VCC | R25 = 10 k von SD_VCC an GND (330 µA nur bei eingeschaltetem Speicher) |
| R3 Motor 2,7 V an SYS | Motor ersetzt (siehe unten); Firmware-Regel PWM ≥ 20 kHz, Mittelwert ≤ 3,0 V (README) |
| R4 MTDI-Pull-up im Reset | geprüft: Datenblatt v1.6, Tabelle 2-1 (MTDI „IE“, kein WPU) und Tabelle 3-1 (MTDI floatend). Der 100-k-Pulldown hält das Gate LOW. Kein Handlungsbedarf, am Gerät beim Bring-up beobachten |
| H1 GPIO15 | Doku und Skript korrigiert: floatend |
| H2 Mikrofon-Entkopplung | C11/C12 = 1 µF |
| H5, H6, H8, H11 | als Firmware-Regeln in `docs/hardware/v2/README.md` (Task_35) |
| H3, H4, H13, H14 | nicht umgesetzt: kurze Leitungen (< 25 mm), Platz; Prüfung beim Bring-up (Task_37) |
| H7 | Standby-Strom wird in Task_37 gemessen, Zahlen im README bleiben „gerechnet“ |
| H15 | EVPAKE31A: Pins 1/3 = Kontakt A, 2 = Kontakt B laut EasyEDA-Symbol; beim Bring-up mit dem Durchgangsprüfer bestätigen |
| H17 | entfällt: Motor ist jetzt ein Münzmotor mit Litzen, nicht im Reflow |
| H18 | LCSC-Nummern am 2026-12-15 über den jlcsearch-Spiegel geprüft (Basic/Extended); vor der Bestellung im JLCPCB-Warenkorb erneut prüfen |

**Zusatzbefund (eigene Prüfung):** Der SMD-Motor Z3OC1T8219731 ist laut Maßzeichnung bis 4,6 mm hoch und passt nicht in die 3,0 mm unter dem Akku. Ersatz ist der Münzmotor LCM0720A3134F (C2895081, Ø 7 × 2,1 mm, 3 V) an den Lötpads MT1/MT2. Die Verdrahtung (Low-Side-FET, Freilaufdiode) bleibt gleich.
