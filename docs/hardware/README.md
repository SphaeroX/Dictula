# Hardware-Unterlagen

> Wann lesen: wenn du Pins, Bauteile, Gehäuse oder Platinenmaße brauchst. Pinout und Eigenheiten stehen in `docs/architecture.md`.

Die Platine ist gefertigt und final (Diktiergerät V3, EasyEDA-Projekt, Originaldateien verloren). Nichts hier wird geändert; `kicad/` ist eine Rekonstruktion für Dokumentation und eine spätere Revision.

**Hardware V2** (zweite Generation, in Planung seit 2026-12-15) liegt getrennt unter [`v2/`](v2/README.md): Anforderungen, Entscheidungen des Nutzers, Grobkonzept, Stückliste und Pin-Entwurf.

| Datei | Inhalt |
|---|---|
| `schematic.png` | Schaltplan „Diktiergerät V3“: ESP32-C3-MINI-1-N4, 2× ICS-43434, LSM6DSL, W25Q128JV, 2 LEDs, USB-C, TP4054 + LDO |
| `kicad/` | **KiCad-10-Projekt**, rekonstruiert (Original-EasyEDA-Dateien verloren): Schaltplan, Platine 37,0 × 22,8 mm passend zum Gehäuse V2, Fertigungsdaten in `kicad/fab/`, Elektronik-Review in `kicad/REVIEW.md`. Details: `kicad/README.md` |
| `mechanics/platine.stl` | 3D-Scan der bestückten Platine inkl. Akku (~40 × 27 × 24 mm) |
| `mechanics/platine.stl.scanruler` | ScanRuler-Projekt: Platinen-Scan gegen die alte Gehäuseschale (Abweichungsanalyse) |
| `mechanics/TS6-THT_H-5.0.step` | Taster TS6 (THT, 6 × 6 mm, Höhe 5,0 mm) als Originalteil |
| `mechanics/Gehaeuse_V2.sc` | **Gehäuse V2**, SolidCraft-Datei mit Featurebaum und Parametern (zum Weiterbearbeiten), Taster als Bauteil eingesetzt |
| `mechanics/Gehaeuse_V2_Unterteil.stl`, `_Deckel.stl`, `_Tasterkappe.stl` | Druckdateien Gehäuse V2, in Einbaulage |
| `mechanics/Gehaeuse_V2.3mf`, `Gehaeuse_V2.step` | alle drei Teile in einer Datei (Slicer bzw. CAD-Austausch) |
| `mechanics/Gehaeuse_V2_Ansichten.png` | Ansichten des Gehäuses V2: geschlossen von beiden Enden, offen mit Platine, Deckel von unten (Farben nur zur Unterscheidung der Teile) |
| `mechanics/Gehaeuse_V2_Schnitte.png` | Schnitte des Gehäuses V2 über dem Scan (Passkontrolle) |
| `mechanics/Gehaeuse_Schale.stl`, `Gehaeuse_Boden.stl` | altes Gehäuse (~45 × 28 × 13 mm), ersetzt: ließ sich nicht montieren (USB-Fenster und Tasteröffnung in den Stirnwänden einer einteiligen Schale) |

Renderbilder und Video für die README liegen in `docs/media/hardware/` und entstehen mit `tools/scripts/render_media.py` aus den Gehäuse-STLs und dem ausgerichteten Platinen-Scan (Aufruf und Wegwerf-venv im Kopf des Skripts; pyrender ist bewusst keine Projektabhängigkeit).

Weitere Dateien entstehen hier während der Umsetzung, z. B. `bring-up.md` (Task_03) und Strommessungen (Task_09/10).

## Gehäuse V2

Außenmaße 53,25 × 27,65 × 12,15 mm, drei Druckteile: Unterteil (Wanne), Deckel (wird aufgeklebt), Tasterkappe. Ausgelegt für eine 0,6-mm-Düse: Wände und Stege 1,2 mm (Stirnwand am Taster 1,8 mm), keine Stützen nötig. Koordinaten wie im Scan: x längs, USB bei −x, Taster bei +x, z = 0 ist die Gehäuseunterseite (Scan-z + 0,55 mm).

**Aufbau**

- **Platine** liegt mit der Unterseite auf z = 5,9: auf einer Leiste an der Längsseite ohne Kabel (+y) und auf einem Eckpfeiler an der USB-Seite. Seitlich führen die Wände, ein Anschlag am Platinenende und eine Eckführung (Spiel 0,12–0,18 mm). Der Deckel drückt mit drei Niederhaltern auf freie Randstreifen der Platine (Unterkante z = 7,65, also 0,15 mm über der Platine).
- **Akku** liegt unter der Platine im selben Fach (1 mm Luft zum Boden für Schaumklebeband). Die Kabel laufen im 2,3 mm breiten Kanal an der Längsseite −y.
- **USB-C**: nach oben offener Ausschnitt in der Stirnwand, die Platine lässt sich deshalb gerade von oben einlegen. Außen eine 0,6 mm tiefe Mulde (11,4 × 6,6 mm) für den Steckerkragen.
- **Mikrofone** (Schallöffnung auf der Platinenunterseite): je ein Schlitz 5,5 × 1,6 mm in der Längswand −y direkt unter der Platine, bei x = −16,7 und x = 14,1.
- **Taster**: eigenes Fach hinter einer Trennwand am Ende +x. Der TS6 liegt auf einem Sockel zwischen zwei Wangen, Stößel zur Stirnwand; die Rückseite stützt sich an der Trennwand ab. Davor sitzt die Tasterkappe (Bund Ø 9,4 innen, Stößel Ø 7,0 in der Öffnung Ø 7,4), 0,2 mm unter der Außenfläche in einer Fingermulde. Zwischen Taster, Kappe und Anlage sind zusammen 0,3 mm Luft: Der Taster ist nie vorgespannt (GPIO9 ist Boot-Strap).
- Für die LEDs gibt es kein Fenster (Positionen nicht vermessen); mit hellem oder transluzentem Filament scheinen sie durch den 1,2-mm-Deckel.

**Montage** (alles von oben)

1. Beinchen des Tasters direkt hinter dem Gehäuse um 90° nach außen biegen oder kürzen (ungekürzt würden sie durch die Trennwand bis zum Akku reichen), Litzen anlöten.
2. Akku mit Schaumklebeband ins Fach, Platine auf die Auflagen legen, USB-Buchse in den Ausschnitt.
3. Tasterkappe von innen in die Öffnung stecken, Taster dahinter auf den Sockel setzen; die Litzen laufen durch den Durchlass in der Trennwand (Seite −y).
4. Deckel aufsetzen (Stege zentrieren ihn in der Wanne) und am Rand verkleben.

**Druck**: Unterteil mit dem Boden, Deckel mit der Außenseite, Kappe mit dem Bund auf dem Druckbett. Kanten am Druckbett sind gefast (0,8 mm).

**Ändern**: `Gehaeuse_V2.sc` in SolidCraft öffnen. Benutzerparameter: `wand`, `wand_taster`, `boden`, `deckel`, `h_innen`, `pcb_auflage`, `pcb_dicke`; alle Features sind benannt (z. B. `Auflage_Laengsseite`, `Mikro1_Schlitz`, `Taster_Sockel`, `Niederhalter_B`). Positionen in der Fläche sind feste Maße aus dem Scan; nach einer Änderung STL neu exportieren.

**Stand**: Passung rechnerisch gegen den Scan geprüft (keine Kollision von Platine, Akku und USB-Buchse mit Unterteil und Deckel, keine Überschneidung der Druckteile untereinander). Druck und Passprobe stehen aus, siehe `docs/test-checklist.md`, Abschnitt 4.

---
Pflege: Neue Hardware-Erkenntnisse (Messwerte, Bring-up-Ergebnisse) hier verlinken.
