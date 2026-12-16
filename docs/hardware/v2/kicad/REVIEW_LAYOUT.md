# Layout-Review Hardware V2 (Task_33)

Stand 2026-12-15. Unabhängiges Review des Layouts `dictula_v2.kicad_pcb`: 22 × 33 × 0,8 mm, 4 Lagen, erzeugt von `tools/scripts/kicad_build_v2.py`. Koordinaten in mm ab der linken oberen Ecke, Blick auf die Akkuseite (F.Cu) wie in KiCad. Die Front (B.Cu) ist gespiegelt.

Grundlage:

- eigener DRC-Lauf mit `kicad-cli pcb drc --schematic-parity --severity-all`: 0 Verstöße, 0 offene Verbindungen, 0 Paritätsfehler
- Auswertung der Platine mit pcbnew (Leiterbahnen je Netz und Lage, Vias, Zonenfüllung, Bohrabstände)
- eigene Lagenbilder (SVG → PNG) und 3D-Renderings von oben, unten und schräg
- Fertigungsdaten in `fab/`, die EasyEDA-Rohdaten in `build/easyeda/` und die aktuellen JLCPCB-Fertigungsgrenzen

## Zusammenfassung

Platzierung, Antennenfreiraum, Mikrofonlöcher, USB-C-Ausschnitt, ESD-Platzierung und die Fertigungsgrenzen sind in Ordnung. Das Routing hat aber eine grundsätzliche Schwäche: Freerouting hat alle vier Lagen als Signallagen genutzt, auch die Versorgung. In1 trägt mit 266 mm die meisten Leiterbahnen aller Lagen. Daraus folgen der einzige **Fehler** (F1, Versorgung des Moduls über dünne, lange Umwege) und die wichtigsten Risiken (R1 keine durchgehende GND-Ebene, R3 Quarz). Die übrigen Risiken lassen sich lokal beheben: Lage der Motor-Lötpads, Vias in Pads, Polaritätskennzeichnung, Nutzen und Bestückungsdrehung.

## Befunde

### F1 – Fehler: 3V3 und SYS laufen über lange 0,15-mm-Umwege, am Modul fehlt die Bulk-Kapazität

**Ort:** Netze 3V3 und SYS. U4 (RT9080) liegt rechts bei (19,9; 13,5), der 3V3-Pin 3 des Moduls U1 links bei (5,1; 8,6).

**Befund 3V3:** Der Weg vom LDO-Ausgang U4.5 (18,95; 12,35) zu U1.3 ist durchgehend 0,15 mm breit:

1. Via (18,95; 11,79), dann auf In2 senkrecht bei x = 18,47 nach unten bis Via (20,03; 24,45)
2. auf In1 diagonal zurück zu Via (11,51; 19,24)
3. auf B.Cu durch die Pads von R14 und R8 (Daisy-Chain) zu Via (3,17; 12,16)
4. auf F.Cu zu U1.3

Das sind etwa 40 mm Leiterbahn und 4 Vias, davon ~20 mm auf Innenlagen mit 0,5 oz Kupfer. Gerechnet (U): ~0,2 Ω und ~40 nH. Am Pin 3 sitzen nur C2 (100 nF, (3,15; 11,1)) und C12 (1 µF für MK2). Der einzige 10-µF-Kondensator C1 sitzt am LDO bei (20,85; 11,1), 16 mm Luftlinie entfernt.

**Befund SYS:** Der LDO-Eingang hängt genauso an einem Umweg:

1. von U3.1 über C7 zu Via (1,53; 25,03)
2. auf In2 hoch bei x ≈ 4,0 bis Via (6,5; 10,0)
3. auf In1 quer unter dem Modul bei y = 10,59 bis Via (18,96; 13,6)

Das sind ~30 mm mit 0,15 mm. Der Motorzweig von SYS ist unter J1 bei y ≈ 24,4 auf 0,127 mm eingeschnürt.

**Begründung:** Funkspitzen des ESP32-C6 (100–350 mA, je nach BLE oder WLAN) erzeugen an ~0,4 Ω Gesamtwiderstand (SYS + 3V3) einen Abfall von 70–140 mV, dazu induktive Einbrüche. Bei Akkuspannungen unter ~3,6 V addiert sich das zum Dropout des RT9080 (Schaltplan-Review H8), und das Modul rutscht in den Brownout. Espressif verlangt die Bulk-Kapazität (10–22 µF) und 100 nF direkt am 3V3-Pin, gespeist über eine breite Zuleitung.

**Abhilfe:**

- In2 als Versorgungslage nutzen: 3V3-Fläche unter Modul und LDO, SYS-Fläche von U3 bis U4 und Motor. Signale von In2 auf F/B verlegen. Alternativ direkte Bahnen mit ≥ 0,4 mm.
- Einen 10-µF-Kondensator (0402/0603) direkt neben U1.3 setzen, z. B. links neben C2; C1 bleibt am LDO-Ausgang.
- Je Lagenwechsel der Versorgung zwei Vias.
- 3V3 nicht durch die Pads der Pull-ups führen (Stich statt Kette).

### R1 – Risiko: keine durchgehende GND-Bezugsebene, sehr wenige GND-Vias

**Ort:** alle Lagen, vor allem In1.

**Befund:**

- Leiterbahnlänge je Lage: F 248 mm, **In1 266 mm**, In2 182 mm, B 188 mm.
- Die GND-Füllung zerfällt auf In1 in 6 Stücke, auf F in 10, auf B in 6, auf In2 in 4.
- Die Hauptfläche auf In1 endet bei y = 23,9. Darunter schneiden SYS (y 24,4–25,0) und MOT_N (y 25,6–26,1) die Lage über fast die ganze Breite.
- Unter dem Modul laufen auf In1 PDM_CLK bei y = 6,96 (x 6,5–17,2, also direkt an der Antennengrenze) und SYS bei y = 10,59.
- GND hat nur 34 Vias, je eines pro Kleinteil-Pad. Unter dem Modul-EP (Pad 49, 3 × 3 Felder um (11; 11)) und entlang der Antennenkante gibt es kein Via, Stitching fehlt ganz.

**Begründung:** Rückströme von PDM-Takt, SD-Takt, USB und Motor-PWM nehmen Umwege. Das bringt Übersprechen auf den Mikrofonpfad (R3, Ton ist Anforderung R3), mehr Abstrahlung und eine schwächere Antennen-Masse am Modul. Der EP ist bei Espressif die thermische und HF-Masse.

**Abhilfe:**

- In1 als reine GND-Ebene reservieren: Regelbereich „keine Leiterbahnen“ für In1 im Freerouting-Lauf, kurze Escape-Stücke höchstens im Ausnahmefall.
- Signale auf F, B und den Rest von In2 legen.
- 4–9 Vias in den EP-Raster des Moduls (zwischen den Feldern oder in den Feldern mit Via-Füllung).
- Eine Via-Reihe entlang y ≈ 6,0 (Unterkante der Antennenzone) und Stitching im Abstand von ~2–3 mm entlang der Ränder.

### R2 – Risiko: Antennenumfeld enger als die Espressif-Empfehlung

**Ort:** Antennenzone y 0–5,6 (alle Lagen kupferfrei, geprüft). Die Antenne des C6-MINI-1 reicht bis y = 5,4 und sitzt bündig an der Oberkante, das ist richtig.

**Befund:**

- Die Metallgehäuse der Mikrofone (Courtyard MK2 x 0,7–4,1 und MK1 x 17,9–21,3, jeweils ab y = 6,0) liegen 0,6 mm unter der Antennenzone und seitlich direkt neben dem Modulkörper (x 4,4–17,6).
- Der Akku liegt laut Konzept unmittelbar unterhalb der Antennenzone hinter der Platine.
- Espressif empfiehlt um die Modulantenne einen metallfreien Bereich (Richtwert 15 mm). Auf 22 mm Breite ist das nicht erreichbar.

**Begründung:** Verstimmung und Reichweitenverlust. Außerdem können HF-Bursts aus dem Sender in die Mikrofone einkoppeln (hörbares Brummen im 625-µs-BLE-Raster ist möglich).

**Abhilfe:**

- Mikrofonlöcher sind Nutzervorgabe, also beibehalten.
- Den PDM_CLK nicht an der Antennengrenze führen (siehe R1).
- GND-Via-Zaun entlang y ≈ 6.
- Im Bring-up (Task_37) RSSI gegen ein DevKit messen und Aufnahmen bei aktivem BLE abhören.
- Wenn das nicht reicht: Mikrofone in V2.1 2–3 mm tiefer setzen.

### R3 – Risiko: 32-kHz-Quarz ohne ruhige Umgebung

**Ort:** Y1 (7,7; 18,3) mit C4 (6,0; 20,3), C5 (9,2; 20,3) und Zuleitungen zu U1.12/13 (6,2/7,0; 15,9).

**Befund:**

- Die Zuleitungen sind kurz (≈ 2,5–3 mm, gut).
- Direkt darunter auf In1 laufen aber PDM_CLK, MOT_G (Motor-PWM), BOOT, CHG_FAULT und LED_G.
- Das PDM_CLK-Via (8,6; 16,5) sitzt ~0,6 mm neben der XTAL32_N-Bahn.
- Auf F.Cu laufen im selben Fenster PDM_CLK, PDM_DAT, USB_DN, BTN und TS_MR.

**Begründung:** Der 32-kHz-Oszillator ist hochohmig und schwach getrieben. Der 1–3-MHz-PDM-Takt und die 20-kHz-PWM koppeln ein. Folgen sind Gangabweichung oder Aussetzer der RTC im Light Sleep, und davon hängt der BLE-Schlaf ab.

**Abhilfe:**

- Regelbereich „nur GND“ auf In1 unter Y1, C4, C5 und den beiden Bahnen.
- GND-Schutzring mit 2–3 Vias auf F.Cu um den Quarz.
- PDM_CLK von Pin 15 zuerst nach rechts oder unten wegführen, nicht über den Quarz.

### R4 – Risiko: Motor-Lötpads weit weg von Treiber, Diode und Motor

**Ort:**

- MT1 (SYS) und MT2 (MOT_N) unten links bei (1,15; 31,6) und (3,4; 31,6)
- Q2 (19,7; 29,25) und Freilaufdiode D2 (19,7; 31,7) unten rechts
- der Münzmotor klebt auf U5 bei (17,4; 21,3)

**Befund:**

- MOT_N läuft 27 mm auf In1 (0,15 mm) quer über die ganze Unterkante, unter den USB-C-Pads hindurch.
- Der Freilaufkreis Motor → MT2 → 27 mm → D2 → SYS → MT1 umschließt fast die halbe Platine.
- Die Litzen müssen ~17 mm unter dem Akku von rechts nach links laufen.

**Begründung:** Eine 20-kHz-PWM mit 85–160 mA und induktiven Abschaltspitzen in einer großen Schleife stört Mikrofone, Quarz und ADC (VSYS_SENSE). Die MOT_N-Bahn ist außerdem einer der Schnitte durch In1 (R1).

**Abhilfe:**

- MT1/MT2 rechts unten direkt neben Q2/D2 setzen, z. B. bei (16,5–17,5; 29–31) auf F, also in der Nähe des Motors.
- D2 unmittelbar zwischen MT1 und MT2.
- MOT_N ≤ 3 mm auf F.Cu.

### R5 – Risiko: Vias in oder an Pads ohne Füllung

**Ort und Befund** (Überdeckung Via-Ring/Pad):

| Ort | Pad | Lage des Vias | Überdeckung |
|---|---|---|---|
| U3 | Pin 5 (GND, Pad 0,2 × 0,5 mm, Raster 0,4) | Via (3,87; 22,45), Mitte im Pad | vollständig, Via breiter als das Pad |
| U3 | EP | Via (2,41; 21,26) am Rand | Mitte im Pad |
| U4 | Pin 2 (GND) | Via (19,68; 14,12) | Mitte im Pad |
| U4 | Pin 5 (3V3) | Via (18,95; 11,79) | 0,18 mm |
| U5 | Pin 4 | – | 0,15 mm |
| J1 | A4B9 und B4A9 (VBUS) | Vias (8,59; 25,1) und (13,41; 25,1) | je 0,125 mm |
| MK1, MK2 | Pin 3 | – | je 0,075 mm |

Die Vias sind abgedeckt (tented), liegen aber teilweise in der Lötstoppöffnung der Pads. Der DRC meldet das nicht, weil die Netze gleich sind.

**Begründung:**

- Lot fließt in die 0,25-mm-Bohrung. Das gibt Lotmangel an WSON- und TSOT-Pins, schwächere Lötstellen am USB-C (mechanisch belastet) und Lot oder Flussmittel unter den Mikrofonen.
- Bei U3 überbrückt der Via-Ring außerdem die Lücke zwischen Pin 4 und Pin 5. Beide sind GND, also kein Kurzschluss, aber eine sinnlose Lötstoppmaske-Insel.

**Abhilfe:**

- `Fanout.ok()` auch gegen Pads des eigenen Netzes prüfen lassen, mit ≥ 0,1 mm Lötstopp-Steg zwischen Via-Ring und Pad, und die Vias neu setzen.
- Alternativ bei JLCPCB „Via-in-Pad, gefüllt und gedeckelt“ bestellen (Aufpreis).

### R6 – Risiko: Akku- und Motorpolarität nicht gekennzeichnet, Lötpads ohne Wärmefalle

**Ort:** BT1 (1,35; 26,4), BT2 (1,35; 29,0), MT1/MT2 (1,15/3,4; 31,6).

**Befund:**

- Die Werte „BAT+/BAT−/MOT+/MOT−“ sind ausgeblendet, auf dem Bestückungsdruck steht keine Polarität (3D-Render oben geprüft). Das Schaltplan-Review H14 hatte das ausdrücklich verlangt, weil ein verpolter Akku den BQ25185 zerstört (BAT abs. min. −0,3 V).
- BT2 (GND) ist voll an vier GND-Lagen angebunden. Das Handlöten der Akkulitze wird schwer, kalte Lötstellen sind möglich.

**Abhilfe:**

- Gut lesbares „+“ und „−“ (≥ 1 mm Schrift, 0,15 mm Linie) neben BT1/BT2 und MT1/MT2.
- Wärmefallen (Thermal Relief) für BT2, MT-Pads und TP2.

### R7 – Risiko: Nutzen und Trennen

**Ort:** linke Kante (SW1), Unterkante (USB-C-Ausschnitt).

**Befund:**

- Der Stößel von SW1 steht 0,3 mm über die linke Kante hinaus (Courtyard bis x = −0,5).
- J1 steht 0,19 mm über die Unterkante hinaus.
- Ritzen (V-Cut) ist damit unmöglich, es geht nur gefräster Nutzen mit Stegen.
- C6/C7 (0603, 10 µF) und C12 liegen 0,5–0,9 mm von der linken Kante entfernt. Ein Trennsteg dort bricht MLCCs.
- Passermarken gibt es keine. Das ist bei „Panel by JLCPCB“ in Ordnung, weil JLCPCB sie auf die Ränder setzt.

**Abhilfe:** In der Bestellanleitung (README) festlegen:

- „Panel by JLCPCB“, gefräst, Abstand ≥ 2 mm, Stege mit Mausbissen nur an der Ober- und rechten Kante
- keine Stege an der linken Kante (Taster) und an der Unterkante (USB)
- Ränder mit Passermarken

Alternativ einen eigenen Nutzen mit KiKit erzeugen und die Stegpositionen festlegen.

### R8 – Risiko: Bestückungsdrehung der Front-LED

**Ort:** D1 (XL-1615RGBC-RF) auf B.Cu bei (11,0; 22,5), CPL „Bottom, 0°“.

**Befund:**

- Die Ursprünge und die 0°-Lage der EasyEDA-Footprints stimmen mit den KiCad-Footprints überein. Geprüft habe ich U1, MK1/2, J1, SW1, D1, U2 und U3: Die Padlagen relativ zum Ursprung sind identisch.
- Die Oberseite ist deshalb vermutlich richtig.
- Auf der Unterseite deuten JLCPCB und KiCad die Drehung aber häufig unterschiedlich (Spiegelung). D1 ist das einzige gepolte Teil auf B.

**Abhilfe:**

- In der Bestückungsvorschau von JLCPCB Pin 1 und die gemeinsame Anode (Pad 2 = 3V3) von D1 prüfen und die Drehung dort korrigieren.
- Ebenso Q1/Q2, D2, U2–U4 und MK1/MK2 (180°) in der Vorschau gegenprüfen.

### Hinweise

- **H1 USB:**
  - USBLC6 (U2) sitzt ~4 mm hinter der Buchse in Durchfluss-Führung, CC-Widerstände direkt an der Buchse, ESD-GND-Via (11,0; 20,17). Gut.
  - Längen D+ 10,95 mm, D− 11,71 mm, beide mit einem In2-Kreuzungsstück. Für Full-Speed unkritisch.
  - Unter den Paaren schneiden VBUS (In1, y 25,25–25,38), SYS und 3V3 die Bezugsfläche. Mit R1 wird das sauber.
- **H2 PDM:**
  - PDM_CLK ist eine Kette U1 → MK2 (≈ 8,5 mm) → MK1 (≈ 18 mm), dazu ein Stich von 15 mm auf In2 zu TP8 (20,7; 26,2).
  - Für ~3 MHz elektrisch unkritisch, aber eine Abstrahlfläche. Den Stich kürzen (TP8 näher an MK1) oder ein 0-Ω/33-Ω-Platz an U1.15 (Schaltplan-Review H3).
- **H3 Entkopplung (kleinere Abstände):**
  - C11 (1 µF für MK1) sitzt am LDO-Ausgang, nicht am Mikrofon: 2,8 mm Weg über In2. Besser neben MK1.2 (18,75; 8,98).
  - C8 (BAT, 1 µF) liegt hinter BT1, ~5 mm Weg mit zwei Vias von U3.2. Näher an U3 setzen.
  - C10 (Filter VSYS_SENSE) sitzt rechts bei (20,85; 16,0), GPIO3 und R10/R11 dagegen links. Neben R11 oder Pin 6 legen.
  - In Ordnung sind: C9 (LDO-Eingang, ~1,4 mm), C1 (LDO-Ausgang, ~1,5 mm), C6/C7 am Lader (~2 mm), C14/C15 auf B direkt unter U5.8 (ein Via).
- **H4 Lader thermisch:** Bei 64 mA Ladestrom und 4,5 V SYS ist die Verlustleistung klein (< 0,15 W, U). Ein EP-Via genügt. Beim Umbau nach R5 lieber 2–3 Vias neben das EP setzen.
- **H5 SD-Schalter:** Q1 (19,7; 25,95) sitzt 7 mm unter U5. SD_VCC läuft 9,8 mm auf F (0,15 mm), C14/C15 sitzen am Verbraucher. Funktional in Ordnung. Die 3V3-Zuleitung zu Q1 hängt an der langen In2-Bahn aus F1 und wird mit der 3V3-Fläche mit erledigt.
- **H6 JLCPCB-Grenzen (4 Lagen), alle eingehalten:**

  | Größe | Platine | JLCPCB-Minimum |
  |---|---|---|
  | Leiterbahn / Abstand | 0,127 / 0,127 mm | 0,09 / 0,09 mm |
  | Via | 0,45 / 0,25 mm, Restring 0,1 | Bohrung ≥ 0,15, Pad ≥ Bohrung + 0,1 |
  | Via-Bohrung zu Via-Bohrung | ≥ 0,33 mm | 0,2 mm |
  | Via-Bohrung zu Leiterbahn | ≥ 0,227 mm | 0,2 mm |
  | Innenlage Via zu Kupfer | 0,25 mm | 0,2 mm |
  | PTH zu Leiterbahn | ≥ 0,405 mm (SW1), 0,463 (J1) | 0,28 mm |
  | NPTH-Mikrofonloch | 0,8 mm | ≥ 0,5 mm |
  | NPTH zu Kupfer | 0,2 mm (Ring) | 0,2 mm, genau an der Grenze |
  | Kupfer zur Kante | 0,25 mm | 0,2 mm |

  Nicht eingehalten: Der Schriftzug „Dictula V2.0“ (0,8 mm hoch, 0,12 mm Linie) liegt unter den JLCPCB-Mindestwerten von 1,0 / 0,15 mm und liegt außerdem über dem Körper von J1. Schrift auf 1,0/0,15 mm vergrößern und verschieben.
- **H7 Testpads:**
  - TP1–TP10 liegen auf der Front im 2,2-mm-Raster und sind nur bei abgenommenem Frontdeckel erreichbar. Für Bring-up und Wiederbelebung (BOOT, EN) genügt das.
  - EN (In2, 21,7 mm) und BOOT (In1, 28,6 mm) haben lange Stiche zu TP5/TP6. EN ist durch C3 1 µF niederohmig, BOOT wird nur beim Reset gelesen, also unkritisch.
- **H8 Mikrofon-Dichtring:**
  - Der Ring auf B.Cu (r = 1,8 mm, ohne Vias und Bauteile) ist richtig.
  - Durch den Ring von MK2 läuft MK2_DAT (0,8 mm vom Loch). Das ist zulässig, Tiefe ~35 µm unter der Maske.
  - Die Regelbereiche heißen vertauscht: „Dichtring_MK1“ liegt am Loch von MK2 bei (2,4; 7,5). Nur die Benennung ist falsch.
- **H9 Mechanik:**
  - Mikrofonlöcher (2,4; 7,5) und (19,6; 7,5) stimmen und liegen mittig im GND-Ring der Footprints.
  - Der Taster sitzt an der linken Kante (von vorne rechts) bei y = 15,4. Die halbe Höhe wäre 16,5; die Abweichung ist für die Griffsymmetrie vernachlässigbar.
  - Der Stößel ragt nur 0,3 mm über die Kante. Das Gehäuse (Task_34) braucht einen Drückfinger.
  - USB-C sitzt 0,19 mm vor der Unterkante, also praktisch bündig.
  - Auf B.Cu sind alle Teile ≤ 0,6 mm hoch. C14 (4,7 µF 0402) liegt mit 0,5 ± 0,1 mm an der Grenze.
- **H10 STEP unvollständig:** `fab/dictula_v2.step` enthält nur Platine und Passive. Modul, Mikrofone, ICs, USB-C, Taster, Quarz und LED haben kein 3D-Modell, beim Modul fehlt die KiCad-Datei. Für das Gehäuse (Task_34) die EasyEDA-3D-Modelle einbinden.
- **H11 Projektdatei:** Das Skript legt die Netzklasse „GND“ (0,2 mm) nur auf der Platine an. In `dictula_v2.kicad_pro` ist GND der Klasse „Power“ zugeordnet. Öffnet man die Platine in der GUI, gelten die Projektregeln. Die Klasse auch in `write_project()` anlegen.
- **H12 0402 an Vollflächen:** GND-Pads sind ohne Wärmefalle an die Flächen angebunden (`ZONE_CONNECTION_FULL`). Bei 0402 ist das ein leicht erhöhtes Tombstoning-Risiko. Optional Thermal Relief für SMD-Pads, Vollanbindung nur für EP und Leistungsteile.

## Bestandene Prüfungen

- **DRC:** 0 Verstöße, 0 offene Verbindungen, Schaltplan-Parität 0, alle Schweregrade. Ausgeschaltet sind nur Silkscreen-Regeln und Texthöhe.
- **Antenne:** Regelbereich „Antenne“ über alle vier Lagen (y 0–5,6, volle Breite), Zonenfüllung beginnt auf allen Lagen erst bei y = 5,6, kein Via und keine Bahn im Bereich. Die Modulantenne endet bündig an der Oberkante.
- **Lagen und Höhen:** Alle hohen Teile auf F (Akkuseite), auf B nur 0402, die LED und Testpads. Nicht bestückte Teile (TP, BT, MT, R13) fehlen in BOM und CPL.
- **Gerber-Paket:** vier Kupferlagen (`.g1/.g2` für innen), Masken, Paste, Druck, Kontur, PTH- und NPTH-Bohrdatei, Job-Datei mit 0,8 mm und 4 Lagen.
- **Ausschnitt und Buchse:** USB-C-Ausschnitt 9,24 × 6,53 mm wie Task_32. Die Schirm-Langlöcher liegen ≥ 0,68 mm neben dem Ausschnitt. CB0.8-Buchse passt zur Platinendicke 0,8 mm.
- **Footprints:** Die Ursprünge der EasyEDA-Footprints stimmen mit den LCSC-Daten überein (Schwerpunkt = Padmitte), Bestückungsversatz ist also nicht zu erwarten.

## Übersicht

| ID | Klasse | Kurzbefund | Ort |
|---|---|---|---|
| F1 | Fehler | 3V3 (~40 mm, 4 Vias) und SYS (~30 mm) als 0,15-mm-Umwege, kein 10 µF am Modul-3V3 | U4 (19,9; 13,5) → U1.3 (5,1; 8,6); U3.1 → U4.1 |
| R1 | Risiko | In1 als Signallage (266 mm), GND zerstückelt, 34 GND-Vias, keine im EP, kein Stitching | ganze Platine, In1 |
| R2 | Risiko | Mikrofone 0,6 mm unter der Antennenzone, Akku dahinter, PDM_CLK an der Antennengrenze | y 5,6–7 |
| R3 | Risiko | Unter und neben dem 32-kHz-Quarz laufen PDM_CLK, MOT_G und andere | Y1 (7,7; 18,3) |
| R4 | Risiko | Motorpads links, Treiber/Diode/Motor rechts, MOT_N 27 mm quer | MT1/MT2, Q2, D2 |
| R5 | Risiko | Offene Vias in Pads (U3 Pin 5/EP, U4 Pin 2/5, U5.4, J1 VBUS, MK Pin 3) | siehe Tabelle R5 |
| R6 | Risiko | Keine +/−-Kennzeichnung an Akku- und Motorpads, BT2 ohne Wärmefalle | BT1/BT2, MT1/MT2 |
| R7 | Risiko | Nutzen nur gefräst möglich (Taster/USB stehen über), MLCC nahe der Kante, Stegpositionen festlegen | linke und untere Kante |
| R8 | Risiko | Drehung/Polarität der Front-LED D1 in der JLCPCB-Vorschau prüfen | D1 (11,0; 22,5) B |
| H1–H12 | Hinweis | USB, PDM-Stich, Entkopplung im Detail, Lader, SD-Schalter, JLCPCB-Grenzen/Schrift, Testpads, Dichtring, Mechanik, STEP, Netzklasse, Thermal Relief | siehe oben |

## Umsetzung (Task_33, 2026-12-15)

| ID | Umsetzung | Prüfung |
|---|---|---|
| F1 | 3V3 (LDO U4.5 → Modulpin 3) und SYS (C7 → C9 am LDO-Eingang) als 0,4-mm-Bahnen auf In2 (`supply_trunks`). C2 am Modulpin ist jetzt 10 µF (C15525). | `test_supply_trunks_are_wide`, `test_3v3_bulk_cap_next_to_module_pin` |
| R1 | In1 ist Power-Lage mit GND-Fläche schon vor dem Routing, Freerouting legt dort nichts ab. GND-Stitching-Vias im 1,4-mm-Raster überall, wo Platz ist (auch zwischen den Masse-Pads unter dem Modul und an der Antennenkante); jede GND-Teilfläche ohne Via bekommt eins. Masse-Pads ohne Platz für ein Via (U2.2) bekommen ein festes Via daneben. | `test_in1_is_an_unbroken_gnd_plane`, DRC |
| R2 | Durch die durchgehende In1-Fläche läuft kein PDM-Takt mehr unter der Antennengrenze; Stitching-Reihe an der Antennenkante. Wirkung auf den Empfang im Bring-up prüfen (Task_37). | Bring-up |
| R3 | Sperrfläche „Quarz“ auf In2 unter Y1, In1 darunter ist GND. | DRC (Sperrfläche) |
| R4 | Freilaufdiode D2 direkt neben MT1/MT2 (links unten); MOT_N läuft quer zu Q2, die Schleife mit dem Motorstrom (SYS → Motor → D2) bleibt klein. | `test_motor_freewheel_diode_at_the_motor_pads` |
| R5 | `Fanout` setzt kein Via mehr in oder an ein Pad, auch nicht desselben Netzes. Vias der Ladepins (BAT, CHG_STAT, CHG_FAULT) sind fest vorgegeben. | `test_no_via_in_pad` |
| R6 | „+“/„−“ im Bestückungsdruck an BT1/BT2 und MT1/MT2; BT2 mit Wärmefalle. Schriftzug 1 mm hoch auf der Front, nicht mehr über J1. | `test_polarity_marks_and_legible_silk` |
| R7 | Bestellhinweis im README: gefräster Nutzen ohne V-Score, Haltestege nur an Ober- und rechter Kante. | Doku |
| R8 | Hinweis in der Bestellanleitung: Drehung von D1 in der JLCPCB-Vorschau prüfen (Task_37). | Bestellung |
| H11 | Netzklasse GND (0,2 mm) auch in `dictula_v2.kicad_pro`. | Projektdatei |
| Gasket-Namen | Sperrflächen heißen jetzt passend „Dichtring_MK1/MK2“. | – |

Nicht umgesetzt: H10 (STEP mit allen 3D-Körpern; für das Gehäuse prüft `tests/tools/test_case_v2.py` stattdessen gegen Courtyards und Höhen), H12 (Wärmefallen für alle 0402-Massepads; JLCPCB lötet 0402 an Vollflächen in der Regel ohne Probleme, Tombstoning im Bring-up beobachten).
