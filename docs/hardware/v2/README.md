# Hardware V2 (in Planung)

> Wann lesen: bevor du an der zweiten Hardware-Generation arbeitest (Konzept, Bauteile, Schaltplan, Layout, Gehäuse, Firmware-Unterstützung). Die gefertigte Platine V1 beschreibt `../README.md`; sie bleibt unverändert.

Stand 2026-12-15: Research (Task_29) abgeschlossen, Entscheidungen E1–E7 vom Nutzer beantwortet. Die maßstäbliche Konzeptzeichnung ist vom Nutzer abgenommen (Task_30, 2026-12-15): https://claude.ai/artifact/K6eDV4W39eebmxGMYBJyF6. Schaltplan mit Review steht (Task_32, `kicad/`, `kicad/REVIEW.md`), Layout und Fertigungsdaten ebenso (Task_33, Abschnitte „Layout“ und „Bestellung bei JLCPCB“). Gehäuse V3 steht (Task_34, Abschnitt „Gehäuse V3“). Firmware-Unterstützung steht (Task_35: Board-Auswahl, PDM-Dezimierer, RGB-LED, Motor, Akkumessung, Deep Sleep per Taster; `docs/architecture.md`, Abschnitt „Hardware V2“). Speicher auf SD-NAND steht (Task_36: Flash-Format 3, `hal_sd` mit Lastschalter). Nächster Schritt: Bestellung (durch den Nutzer, Abschnitt Bestellung bei JLCPCB) und Inbetriebnahme nach `bring-up.md` (Task_37). Die Bauteilrecherche mit Quellen steht in `docs/research/Task_29-hardware-v2-bauteile.md`.

## Anforderungen (Nutzer, 2026-12-15)

| Nr | Anforderung | Herkunft |
|---|---|---|
| R1 | **So klein wie möglich**, Hosentasche, überall dabei | Nutzer, „auf jeden Fall wichtig“ |
| R2 | **So günstig wie möglich**, Fertigung und Bestückung bei JLCPCB, alle Bauteile dort verfügbar | Nutzer |
| R3 | Qualität „richtig sehr gut“, vor allem beim Ton | Nutzer |
| R4 | **Zwei gute PDM-Mikrofone auf der Frontseite**, die beim Halten zum Sprecher zeigt | Nutzer |
| R5 | **Taster seitlich**, mit dem Daumen bedienbar, während die Front zum Sprecher zeigt | Nutzer |
| R6 | **Vibrationsmotor** für Rückmeldung (z. B. „Aufnahme läuft“) | Nutzer |
| R7 | **RGB-LED** (eine LED, mehrere Farben) statt zwei einfarbiger LEDs | Nutzer |
| R8 | **Akku direkt hinter der Platine**, Platine und Akku passen später in ein Gehäuse | Nutzer |
| R9 | **Viel Speicher**, Größenordnung Gigabyte (Vorbild: ReSpeaker-Clip mit 2 GB) | Nutzer, Nachtrag |
| R10 | Wochen Standby, Firmware und App von V1 möglichst weiterverwenden (BLE-Protokoll, Opus, Kern `dictula_core`) | Projektziel |
| R11 | Befunde aus dem V1-Review umsetzen, soweit sinnvoll: Tiefentladeschutz, Akkumessung, USB-ESD, Low-Iq-Regler, definierte Strap-Pins, Testpads | `../kicad/REVIEW.md`, Teil B |

## Entscheidungen (Nutzer, 2026-12-15)

| Nr | Frage | Entscheidung | Begründung / Folge |
|---|---|---|---|
| E1 | Modul oder nackter Chip? | **Modul ESP32-C6-MINI-1-N4** | Nutzer. Mini-Variante mit nacktem Chip frühestens als V2.1 |
| E2 | Akku | **LiPo 402025, ~150 mAh**, mit Schutzplatine, Gesamtlänge inkl. PCM ≤ 26 mm | Vom Agenten gewählt (Nutzer: „wähle du den passenden“). Füllt die Fläche unter der Platine ohne das Antennenende; 5 mm kürzer als 402030. Reicht für ~4 Monate Standby und ~3 h Aufnahme am Stück (siehe Energie) |
| E3 | Taster links oder rechts? | **Rechts**, auf halber Höhe | Nutzer: rechts, „eigentlich egal, weil ich es über Kopf halten kann“. Halbe Höhe, damit der Griff in beiden Richtungen gleich ist |
| E4 | LED seitlich oder auf der Front? | **RGB-LED auf der Front** (XL-1615RGBC-RF) | Nutzer. Folge: beidseitige Bestückung, also JLCPCB-Standard-Bestückung (Nutzen ≥ 70 × 70 mm, ~+57 $ je Auftrag). Die LED ist das einzige Bauteil auf der Front |
| E5 | Speicher | **SD-NAND 4 GB** (CSNP32GCR01-BOW) | Vom Agenten gewählt (Nutzer: „ausreichend und Platz sparend“). Alle SD-NAND-Größen haben dasselbe LGA-8-Gehäuse (6 × 8 mm), mehr Kapazität kostet also keinen Platz und kaum Geld. Ausweichteil SLC 512 MB (MKDV4GIL-AST) auf demselben Footprint, falls der Stromausfall-Test scheitert |
| E6 | Machbarkeitstest auf Entwicklungsboards? | **Nein**, Task_31 entfällt | Nutzer. Ersatz: ESP-IDF v6.1.1 unterstützt Roh-PDM stereo auf einer Leitung am C6 offiziell (`I2S_PDM_RX_SLOT_RAW_FMT_DEFAULT_CONFIG` mit `I2S_PDM_SLOT_BOTH`; die HAL schaltet für Stereo beide Slots ein). Prüfung im Bring-up; Rückfall auf der Platine vorsehen (Testpads, Option für getrennte Datenleitung, Mono mit einem Mikrofon geht immer) |
| E7 | Opus-Bitrate | **24 kbps**, 16 kHz mono (Mittel beider Mikrofone) | Vom Agenten gewählt. Für Wideband-Sprache liegt Opus ab ~20–24 kbps nahe an transparent; Reserve für Störgeräusche. 4 GB reichen für ~340 h. In der App einstellbar (16/24/32 kbps) |

## Grobkonzept

**Aufbau (Smartphone-Bauweise):** Alle hohen Bauteile sitzen auf der **Akkuseite**. Die Gerätefront ist die Platinenseite direkt hinter dem Frontdeckel; darauf sitzen nur flache Teile: die RGB-LED (0,6 mm) hinter einem Fenster im Deckel, 0402-Widerstände und -Kondensatoren und die Testpads (Task_32: auf der Akkuseite reicht die Fläche nicht). Die beiden Mikrofone (Bottom-Port) hören durch je ein 0,8-mm-Loch in der Platine nach vorne. Gründe: Nur Bottom-Port-Mikrofone erreichen bei JLCPCB ≥ 68 dB SNR (Research, Abschnitt 2). In KiCad ist die Akkuseite F.Cu, die Front B.Cu.

Schichtfolge von vorne nach hinten (U, Höhen vor dem Layout prüfen):

| Schicht | Dicke |
|---|---|
| Frontdeckel mit Mikrofon-Dichtringen und LED-Fenster | 1,0 mm |
| Frontbauteile (LED, 0402) – Freiraum oder Taschen im Deckel (Task_34) | 0,6 mm |
| Platine (FR4, 4 Lagen) | 0,8 mm |
| Bauteile, höchstes: Modul 2,4 mm, Münzmotor 2,1 mm (aufgeklebt) | ~3,0 mm |
| Schaumpolster | 0,3 mm |
| Akku 402025 | 4,0 mm |
| Rückdeckel | 1,0 mm |
| **Summe** | **~10,6 mm** (mit Taschen im Deckel ~10 mm) |

**Lageplan (Blick auf die Front, Entwurf):**

```
 Oberkante: Antennenende des Moduls, liegt nicht hinter dem Akku
┌──────────────────────────────┐
│ ░░░░░ Antenne (frei) ░░░░░░░ │
│  ●MIC1  ┌ ─ ─ ─ ─ ─┐   MIC2● │  Mikrofone im oberen Drittel, ~16–18 mm Abstand
│         │ ESP32-C6 │         │
│    (◉)  │ (hinten) │         ▐  Taster rechts, halbe Höhe
│    LED  └ ─ ─ ─ ─ ─┘         │  RGB-LED auf der Front, Fenster im Deckel
│   SD-NAND, Lader, LDO        │
│   (hinten)                   │
│   Motor (unten, weit weg     │
│   von den Mikrofonen)        │
└────────────[USB-C]───────────┘
```

**Maße (Ziel, U):** Platine ~22 × 33 × 0,8 mm (V1: 37,0 × 22,8 × 1,6 mm). Gerät ~25 × 36 × 10 mm ≈ 9 cm³ (Gehäuse V1: 53,25 × 27,65 × 12,15 mm ≈ 17,9 cm³), also etwa **halbes Volumen**. Die Breite gibt der Akku vor (20 mm + Rand), die Länge Akku (25 mm) + Antennenende (~5 mm) + Abstand.

**Mini-Variante (später, V2.1):** nackter ESP32-C6 mit Chip-Antenne, 4 Lagen: Platine ~20 × 28 mm, Gerät ~23 × 31 × 9 mm (U). Braucht Antennenabstimmung mit Netzwerkanalysator; der passende Chip ESP32-C6FH4 ist derzeit nicht lieferbar. Erst sinnvoll, wenn V2.0 elektrisch bewiesen ist (E1).

## Vorläufige Stückliste

Details, Alternativen und Quellen: `docs/research/Task_29-hardware-v2-bauteile.md`. Alle Preise Momentaufnahme 2026-12-15, vor der Bestellung live prüfen.

| Funktion | Teil | LCSC | $ @10 |
|---|---|---|---|
| MCU + Funk | ESP32-C6-MINI-1-N4 | C5736265 | 3,51 |
| 32-kHz-Quarz | SC-32S 32,768 kHz 12,5 pF (3215) | C97606 | 0,20 |
| Mikrofone | 2× Infineon IM73D122V01 (PDM, Bottom-Port, 73 dB) | C5563886 | 4,18 |
| Speicher | SD-NAND 4 GB CSNP32GCR01-BOW | C5440134 | ~4 (U) |
| Speicher-Schalter | AO3401A (P-FET, Basic) + Gate-RC | C15127 | 0,10 |
| Lader | BQ25185DLHR (Power-Path, standalone) | C19725033 | 1,48 |
| 3,3 V | RT9080-33GJ5 | C841192 | 0,12 |
| Akkumessung | 2 × 1 MΩ + 100 nF an SYS | C26083, C1525 | < 0,01 |
| USB-C | TYPE-C 16P CB0.8 (versenkt) | C2906289 | 0,10 |
| ESD | USBLC6-2P6 | C15999 | 0,22 |
| Vibration | Münzmotor LCM0720A3134F (Ø 7 × 2,1 mm, 3 V, Litzen; von Hand an Lötpads MT1/MT2, separat bei LCSC bestellen) + AO3400A + 1N5819WS + 100 Ω + 100 kΩ | C2895081, C20917, C191023 | ~0,60 |
| RGB-LED (Front) | XINGLIGHT XL-1615RGBC-RF (1,6 × 1,5 × 0,6 mm, gemeinsame Anode) + 3 Widerstände | C965840 | 0,03 |
| Taster | Panasonic EVPAKE31A (seitlich) | C569760 | 0,17 |
| Passive | ~30 × 0402 (Basic) | – | ~0,30 |
| Akku | LiPo 402025 ~150 mAh mit Schutzplatine, Lötpads | – | ~2–4 (U) |

**Teile ≈ 16 $ je Gerät ohne Akku.** Je Auftrag bei JLCPCB (Standard-Bestückung, beidseitig wegen der Front-LED): 51,12 $ Einrichtung + 16,42 $ Schablone + 1,53 $ je Teiletyp (~25 Typen ≈ 38 $) + Platinen im Nutzen ≥ 70 × 70 mm + Lötstellen + Versand, also ~110 $ Fixkosten (U). Mit Standard-Bestückung wären auch BGA-Teile möglich; der Lader bleibt trotzdem der BQ25185, weil er ohne Firmware sicher lädt (der BQ25180 startet mit 10 mA Ladestrom und braucht I2C bei jedem Start).

## Pinbelegung (Schaltplan, Task_32)

Festgelegt im Schaltplan `kicad/dictula_v2.kicad_sch` (erzeugt von `tools/scripts/kicad_build_v2.py`) gegen die Pinliste des ESP32-C6-MINI-1 (Datenblatt v1.5). Die Tabelle ist die Referenz für `tests/tools/test_kicad_v2.py` (Modulpin → Netz) und für die Board-Konfiguration der Firmware (Task_35).

| Modulpin | GPIO | Netz | Funktion und Regel |
|---|---|---|---|
| 12 | GPIO0 | `XTAL32_P` | 32-kHz-Quarz SC-32S (CL 12,5 pF, 2 × 18 pF), Light Sleep mit BLE |
| 13 | GPIO1 | `XTAL32_N` | 32-kHz-Quarz |
| 5 | GPIO2 | `BTN` | Taster gegen GND, interner Pull-up; LP-GPIO, weckt aus Light und Deep Sleep; **kein Strap-Pin** |
| 6 | GPIO3 | `VSYS_SENSE` | ADC1_CH3, Teiler 1 M / 1 M an SYS + 100 nF |
| 9 | GPIO4 | `CHG_STAT` | BQ25185 STAT2 (LOW = lädt), 10 k Pull-up; MTMS-Strap wirkt nur auf SDIO-Flanken |
| 10 | GPIO5 | `MOTOR_EN` | Münzmotor: Gate AO3400A über 100 Ω, 100 k Pulldown (Motor aus im Reset); MTDI-Strap wie oben |
| 15 | GPIO6 | `PDM_CLK` | PDM-Takt beider Mikrofone |
| 16 | GPIO7 | `PDM_DAT` | PDM-Daten: MK1 (L/R = GND, fallende Flanke) und über R12 MK2 (L/R = VDD, steigende Flanke) |
| 22 | GPIO8 | `CHG_FAULT` | BQ25185 STAT1 (LOW = Fehler), 10 k Pull-up = Strap-Pegel HIGH; beim Flashen ohne USB-Fehlerzustand unkritisch |
| 23 | GPIO9 | `BOOT` | Strap: 10 k Pull-up, Testpad BOOT (an GND beim Reset = Download-Modus) |
| 17 | GPIO12 | `USB_DN` | USB D− (USB-Serial-JTAG: Konsole, Flashen), ESD USBLC6-2P6 |
| 18 | GPIO13 | `USB_DP` | USB D+ |
| 19 | GPIO14 | `SD_PWR_EN` | Lastschalter AO3401A für den SD-NAND, LOW = an; 100 k Pull-up am Gate (aus im Reset), 10 k / 100 nF Sanftanlauf (~1 ms), 10 k Entladung an SD_VCC |
| 20 | GPIO15 | `PDM_DAT2` | Strap (JTAG-Quelle, ohne internen Pull-up; wirkt nur mit gebrannten JTAG-eFuses), nur Option K1: R13 bestücken, R12 entfernen → MK2 auf eigener Leitung |
| 24 | GPIO18 | `SD_CS` | SD-NAND CS/DAT3, 47 k Pull-up an SD_VCC |
| 25 | GPIO19 | `SD_CLK` | SD-NAND SCLK |
| 26 | GPIO20 | `SD_MOSI` | SD-NAND DI/CMD, 47 k Pull-up an SD_VCC |
| 27 | GPIO21 | `SD_MISO` | SD-NAND DO/DAT0, 47 k Pull-up an SD_VCC |
| 28 | GPIO22 | `LED_R` | LED rot, Kathode über 470 Ω, aktiv LOW, LEDC-PWM |
| 29 | GPIO23 | `LED_G` | LED grün über 330 Ω |
| 30 | GPIO17 | `LED_B` | LED blau über 200 Ω (U0RXD: nach dem Start frei) |
| 31 | GPIO16 | `UART_TX` | U0TXD: ROM-Ausgabe beim Start, nur Testpad TX |
| 8 | EN | `EN` | 10 k Pull-up, 1 µF, Testpad |
| 3 | 3V3 | `3V3` | RT9080-33 (Iq 2 µA) an SYS, 10 µF + 100 nF |

Nicht angeschlossen (NC laut Datenblatt): Pins 4, 7, 21, 32–35. GND: 1, 2, 11, 14, 36–53.

**Firmware-Regeln (Task_35):** SD-Leitungen vor dem Abschalten von SD_VCC hochohmig oder LOW setzen und die internen Pull-ups von GPIO18–21 abschalten (Rückspeisung über Pull-ups und Schutzdioden); nach dem Abschalten ≥ 0,3 s warten, bevor SD_VCC wieder eingeschaltet wird (Entladung über R25). Internen Pull-up an GPIO3 (Messteiler) abschalten, PDM-Daten (GPIO7) im Schlaf mit Pulldown. Motor-PWM ≥ 20 kHz (kein hörbarer Ton für die Mikrofone). STAT2 (GPIO4) entprellen: ohne Akku wechselt es ständig. Abschaltgrenze der Firmware ~3,45 V an SYS (Dropout RT9080). GPIO2 als Weckquelle mit internem Pull-up im Schlaf halten. Akkuspannung = 2 × ADC-Wert (an SYS; mit USB 4,5 V statt Akkuwert). Motor-PWM auf 3,0 V Mittelwert begrenzen (Tastgrad 3,0 V / V_SYS).

**Vibrationsmotor (Task_32):** Der im Konzept vorgesehene SMD-Motor Z3OC1T8219731 ist laut Maßzeichnung bis 4,6 mm hoch und passt nicht in die 3,0 mm unter dem Akku. Ersatz: Münzmotor LCM0720A3134F (C2895081, Ø 7 × 2,1 mm, 3 V, 85 mA, Klebefläche, Litzen). Er klebt flach auf dem SD-NAND (0,75 + 2,1 mm ≤ 3,0 mm), die Litzen werden wie der Akku von Hand an MT1 (+, SYS) und MT2 (−, Drain) gelötet. Gehäusemaß bleibt.

**Lader (BQ25185, SLUSF65B):** ICHG = 300 V / R_ISET: 4,7 k → 64 mA (0,4 C bei 150 mAh; Abschaltung bei 10 %). ILIM/VSET 18 k → 4,2 V Ladeschluss, 500 mA Eingangsstrom. CE an GND (Laden immer frei). TS/MR: 10 k an GND statt NTC; Testpad MR mit USB > 10 s an GND, dann USB ab = Lagermodus (3,2 µA), Aufwecken nur durch USB. STAT1/STAT2 (offener Drain): beide HIGH = fertig/ohne USB, STAT2 LOW = lädt, STAT1 LOW = Fehler. Tiefentladeschutz (R11): BUVLO trennt BAT von SYS unter 3,0 V (Abschnitt 6.3.7.2); der Messteiler hängt an SYS und belastet den Akku danach nicht mehr.

## Layout (Task_33)

Erzeugt von `tools/scripts/kicad_build_v2.py` (ohne Option: Schaltplan, Platine, Routing, Fertigungsdaten; `--no-route` nur Platzierung; `--fab-only` nur Fertigungsdaten). Ergebnis: `docs/hardware/v2/kicad/dictula_v2.kicad_pcb`, DRC ohne Meldung (mit Schaltplan-Abgleich).

- **Platine:** 22 × 33 × 0,8 mm, 4 Lagen. USB-C sitzt als Mid-Mount in einem Ausschnitt 9,24 × 6,53 mm an der Unterkante, die Steckerfront bündig mit der Kante. Koordinaten unten: Ursprung oben links, Blick auf die Akkuseite (F.Cu); von vorne gesehen ist x gespiegelt (x_front = 22 − x).
- **Antenne:** Streifen 0–5,6 mm an der Oberkante kupferfrei auf allen Lagen (Sperrfläche), das Antennenende des Moduls liegt bündig an der Kante.
- **Mikrofone:** Schalllöcher bei (2,4 | 7,5) und (19,6 | 7,5) mm, auf der Front je ein Ring r = 1,8 mm ohne Vias als Auflage für die Dichtung.
- **Akkuseite (F.Cu):** Modul (11 | 11), Lader links unten, LDO rechts, SD-NAND rechts unten (Münzmotor klebt darauf), USB-ESD mittig über der Buchse, CC-Widerstände direkt hinter den CC-Pins, Taster an der linken Kante bei y = 15,4 mm (von vorne: rechte Seite), Akku-Lötpads BT1/BT2, Motor-Lötpads MT1/MT2 und Freilaufdiode D2 links unten, Lastschalter Q1 und Motor-FET Q2 rechts unten.
- **Front (B.Cu):** LED mittig bei y = 22,5 mm, Vorwiderstände daneben, Pull-ups, Teiler und RC-Glieder im Raster unter dem Modul, Testpads in den unteren Ecken (TP1–TP6 links, TP7–TP10 rechts).
- **Routing:** Freerouting auf allen vier Lagen, GND ausgenommen (`-inc GND`). Jedes GND-Pad der kleinen Teile bekommt vorher ein eigenes Via, danach wird GND auf allen Lagen gegossen. Der USB-C-Fächer (D+/D− wechseln an der Buchse ab), die CC-Widerstände und einige Engstellen (ILIM, Fan-out-Vias) sind im Skript fest vorgegeben. Freerouting arbeitet mit 0,15 mm Abstand, die Regel ist 0,127 mm.
- **Regeln:** Leiterbahn/Abstand ≥ 0,127 mm, Vias 0,45/0,25 mm (Restring 0,1 mm), Versorgungsnetze 0,15–0,2 mm.
- **Lagen:** In1 ist eine durchgehende GND-Ebene (keine Leiterbahnen), Signale auf F, In2 und B. 3V3 (LDO → Modulpin 3, dort 10 µF) und SYS (Lader → LDO) laufen als 0,4-mm-Bahnen auf In2. GND-Vias im Raster (Stitching, auch zwischen den Masse-Pads unter dem Modul und an der Antennenkante); kein Via in einem Pad.
- **Motor:** Lötpads MT1 (+)/MT2 (−) links unten, die Freilaufdiode D2 direkt daneben; der Motor klebt rechts auf dem SD-NAND, seine Litzen laufen verdrillt nach links. Akku- und Motorpads sind mit + und − beschriftet, BT2 hat eine Wärmefalle zum Löten.
- **Quarz:** unter Y1 auf In2 keine fremden Bahnen oder Vias (Sperrfläche „Quarz“).
- **Review:** `kicad/REVIEW_LAYOUT.md` (unabhängiger Subagent), Umsetzung am Ende des Berichts.
- **Bauhöhen:** Tabelle in `tests/tools/test_kicad_v2.py` (`HEIGHT_MM`): Akkuseite ≤ 3,0 mm (Modul 2,4 mm, SD-NAND 0,8 + Münzmotor 2,1 mm), Front ≤ 0,6 mm. Geschätzt und am Muster zu messen: USB-C, Taster.

## Bestellung bei JLCPCB (Task_33)

Der Nutzer bestellt. Dateien in `docs/hardware/v2/kicad/fab/`:

| Datei | Zweck |
|---|---|
| `dictula_v2_gerber.zip` | Gerber (4 Kupferlagen) und Bohrdaten |
| `dictula_v2_bom.csv` | Stückliste im JLCPCB-Format (Comment, Designator, Footprint, LCSC Part #) |
| `dictula_v2_cpl.csv` | Bestückungsdaten beider Seiten (Designator, Mid X, Mid Y, Layer, Rotation) |
| `dictula_v2_schaltplan.pdf`, `dictula_v2_akkuseite.pdf`, `dictula_v2_front.pdf` | Prüfung und Löten von Hand |
| `dictula_v2.step` | 3D-Modell für das Gehäuse (Task_34); viele EasyEDA-Teile ohne 3D-Körper |

**Leiterplatte:** Gerber-ZIP hochladen. Lagen 4, Dicke 0,8 mm, Material FR-4, Lagenaufbau Standard ohne Impedanzkontrolle, Oberfläche ENIG (flache Pads für LGA-Speicher und Modul), Lötstopp grün oder schwarz, Bestückungsdruck weiß, Vias „Tented“, „Remove Order Number“ wählen. Nutzen: „Panel by JLCPCB“ (die Platine ist kleiner als 70 × 70 mm, beidseitige Bestückung braucht Ränder und Passermarken; JLCPCB setzt sie). Im Bemerkungsfeld angeben: **gefräster Nutzen ohne V-Score, Haltestege nur an Ober- und rechter Kante** – an der linken Kante steht der Tasterstößel 0,3 mm über, an der Unterkante sitzt die USB-Buchse (Layout-Review R7).

**Bestückung (PCBA):** Typ „Standard“, beide Seiten („Assembly Side: Both Sides“), Menge mindestens 2 Stück. BOM und CPL hochladen. Dann prüfen:

1. Jede Zeile hat ein Teil mit Lagerbestand. Fehlt eins, ein gleichwertiges Teil derselben Bauform wählen und die LCSC-Nummer im Skript (`LCSC` in `kicad_build_v2.py`) nachziehen.
2. In der Bestückungsvorschau Lage und Drehung prüfen, vor allem: U1 (Antenne zur Oberkante), MK1/MK2 (Schallloch über dem Platinenloch), U3, U4, U5, J1, D1, Q1, Q2, D2, Y1, SW1. Die Footprints stammen aus den EasyEDA-Daten der LCSC-Teile; falsche Drehungen nur in der Vorschau korrigieren.
3. Nicht bestückt werden: R13 (DNP, Option K1), Testpads TP1–TP10, Akku- und Motor-Lötpads. Der Taster SW1 hat zwei Durchsteck-Haltestifte (GND); JLCPCB lötet sie bei der Standard-Bestückung von Hand (Aufpreis für THT-Lötstellen).
4. Separat bestellen (LCSC oder Händler): Akku 402025 (150 mAh, mit Schutzschaltung), Münzmotor LCM0720A3134F (C2895081).

**Kosten (U, 2026-12):** 5 Platinen 4 Lagen + Bestückung von 2 Stück, Bauteile ~15 $ je Gerät; Gesamt grob 60–90 $ plus Versand.

## Gehäuse V3 (Task_34)

Außenmaße **24,7 × 35,7 × 10,95 mm** (≈ 9,7 cm³, Gehäuse V2: 17,9 cm³), zwei Druckteile: Schale (Front und Wände) und Rückdeckel. Ausgelegt für eine 0,6-mm-Düse: Wände 1,2 mm, Front und Deckel 1,0 mm, keine Stützen. Die Schale druckt auf der Front, der Deckel auf seiner Außenseite.

Koordinaten im Modell: x = Platinen-x, y = −Platinen-y (Blick auf die Akkuseite, Antenne oben), z = 0 an der Außenseite der Front.

| Schicht (z) | von – bis |
|---|---|
| Front | 0 – 1,0 |
| Spalt für Frontteile (≤ 0,6 mm) | 1,0 – 1,65 |
| Platine | 1,65 – 2,45 |
| Bauteile (höchstes 3,0 mm mit Motor) | 2,45 – 5,45 |
| Schaumpolster | 5,45 – 5,75 |
| Akku 402025 (4,2 mm mit Reserve) | 5,75 – 9,95 |
| Rückdeckel | 9,95 – 10,95 |

- **Platine** liegt mit der Front auf: Leiste unter dem Antennenstreifen (kupferfrei), die zwei Dichtringe, zwei Leisten an der Unterkante neben der USB-Buchse und drei Stützen Ø 1,6 mm an Stellen ohne Frontteile. Seitlich führen die Wände (Spiel 0,15 mm). Von hinten drückt der Akku über das Schaumpolster.
- **Mikrofone:** Kanal Ø 1,0 mm durch Front und Dichtring (1,65 mm lang, kurz und weit), außen ein Trichter Ø 2,4 mm. Der Dichtring (Ø 3,2 mm) liegt geschlossen auf der kupferfreien Ringfläche der Platine (Sperrfläche „Dichtring“ im Layout).
- **LED-Fenster:** Loch Ø 1,6 mm über D1. Wer es geschlossen will: mit einem Tropfen klarem UV-Harz füllen.
- **Taster:** Die Seitenwand bei der Taste ist eine federnde Zunge (9 × 3,1 mm, 1,0 mm dick, frei geschnitten durch 0,7-mm-Schlitze, außen ein Druckpunkt Ø 2,4 mm). Ihre Innenseite steht `taster_luft` = 0,03 mm vor dem Stößel des EVPAKE31A (0,305 mm über der Platinenkante, 0,12 mm Hub): ohne Druck nicht vorgespannt, mit leichtem Druck (~2–4 N) schaltet er.
- **USB-C:** Öffnung 9,2 × 3,6 mm vor der Buchse, außen eine 0,8 mm tiefe Mulde 12,4 mm breit für den Steckerkragen (die Wand vor der Buchse ist nur 0,4 mm, damit der Stecker voll einrastet).
- **Rückdeckel:** mit umlaufendem Steg (0,8 mm), der in die Schale greift (Spiel 0,1 mm). Erst nach der Passprobe verkleben.
- **Akku:** 20 × 26 mm Platz zwischen den Stegen, nicht hinter dem Antennenstreifen (y ≥ 6 mm).

**Montage:**

1. Akku- und Motorlitzen an BT1 (+)/BT2 (−) und MT1 (+)/MT2 (−) löten (Beschriftung auf der Akkuseite), Münzmotor auf das SD-NAND kleben.
2. Platine mit der Front nach unten in die Schale legen, USB-Buchse zuerst in die Öffnung.
3. Schaumpolster (0,3 mm, doppelseitig) auf Modul und Motor, Akku darauf; Litzen seitlich verlegen.
4. Deckel aufsetzen, Passprobe (`docs/test-checklist.md`, Abschnitt 6), dann mit zwei Tropfen Sekundenkleber oder Klebeband verkleben.

**Dateien** (`mechanics/`):

| Datei | Inhalt |
|---|---|
| `Gehaeuse_V3.sc` | SolidCraft-Modell mit benannten Features und Parametern (`wand`, `front`, `spalt`, `bauteile`, `schaum`, `akku`, `deckel`, `spiel`, `taster_luft`, `kanal`, `dicht_r`) |
| `Gehaeuse_V3_Druck.3mf` | Druckdatei, beide Teile auf ihrer Druckfläche |
| `Gehaeuse_V3_Einbaulage.stl` | beide Teile in Einbaulage (für die Passprüfung `tests/tools/test_case_v2.py`) |
| `Gehaeuse_V3.step` | CAD-Austausch |
| `Gehaeuse_V3_Front.png`, `Gehaeuse_V3_Rueckseite.png` | Ansichten |

**Passprüfung** (rechnerisch, `tests/tools/test_case_v2.py`): Platine, alle Bauteile (Courtyards und Höhen), Akku und Polster kollidieren nicht mit dem Gehäuse; Schallkanäle und LED-Fenster sind offen, die Dichtringe geschlossen; vor der USB-Buchse ist Platz für den Steckerkopf; die Tasterzunge steht mit Luft vor dem Stößel und ist frei geschnitten. Das Platinen-STEP enthält viele Bauteile ohne 3D-Körper, darum prüft der Test gegen die KiCad-Daten statt gegen das STEP.

## Energie und Laufzeit (gerechnet, U)

| Zustand | Strom | Laufzeit (150 mAh, 85 % nutzbar) |
|---|---|---|
| Standby, Light Sleep mit 32-kHz-Quarz, Taster weckt sofort | ~45 µA | ~4 Monate |
| Standby, Deep Sleep | ~17 µA | ~10 Monate (Selbstentladung dominiert) |
| Aufnahme (160 MHz, 2 Mikrofone, SD-NAND an) | ~40 mA | ~3 h am Stück |

V1 zum Vergleich: ~215–248 µA Standby (~30 Tage), 16 MB Speicher (~2,2 h Audio). V2 mit 4 GB bei 24 kbps: ~340 h Audio.

## Ablauf

Roadmap-Tasks: Task_30 Konzept-Abnahme (erledigt) → Task_32 Schaltplan mit Review (erledigt) → Task_33 Layout und Fertigungsdaten mit Review → Task_34 Gehäuse V3 → Task_35/36 Firmware (Board-Unterstützung mit PDM-Dezimierer, Speicher-Format) → Task_37 Bestellung und Inbetriebnahme. Task_31 (Machbarkeitstest) entfällt (E6). Details in `Roadmap/Tasks/`.
