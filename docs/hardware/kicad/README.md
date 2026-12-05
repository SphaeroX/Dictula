# KiCad-Projekt der Platine (rekonstruiert)

> Wann lesen: wenn du Schaltplan oder Layout der Platine brauchst, eine Platinenrevision planst oder Fertigungsdaten suchst.

Die Original-EasyEDA-Dateien („Diktiergerät V3“) sind verloren. Dieses KiCad-10-Projekt bildet die gefertigte Platine nach (Task_25): elektrisch aus `../schematic.png` und dem Pinout in `docs/architecture.md`, mechanisch aus dem Platinen-Scan und dem Gehäuse V2. **Die Hardware bleibt final**; das Projekt ist Dokumentation und Ausgangspunkt für eine spätere Revision.

## Dateien

| Datei | Inhalt |
|---|---|
| `dictula.kicad_pro` / `.kicad_sch` / `.kicad_pcb` | Projekt, Schaltplan (A3, eine Seite), Platine (2 Lagen, 37,0 × 22,8 × 1,6 mm) |
| `Dictula.kicad_sym`, `Dictula.pretty/` | Projektbibliothek: ESP32-C3-MINI-1 (Symbol + Footprint), TP4054, ICS-43434 (SD als Tri-State) |
| `sym-lib-table`, `fp-lib-table` | binden die Projektbibliothek ein (`${KIPRJMOD}`) |
| `fab/dictula_gerber.zip` | Gerber + Excellon (JLCPCB-tauglich) |
| `fab/dictula_bom.csv`, `fab/dictula_cpl.csv` | Stückliste und Bestückungsdaten (Oberseite) |
| `fab/dictula_schaltplan.pdf`, `fab/dictula_top.pdf`, `fab/dictula_bottom.pdf` | Schaltplan und Lagen als PDF |
| `fab/dictula.step` | 3D-Modell der bestückten Platine |
| `REVIEW.md` | Elektronik-Review (Befunde, Empfehlungen für eine Revision) |

## Erzeugen

Alles entsteht aus `tools/scripts/kicad_build.py` (Netzliste, Bauteilwerte, Platzierung). Änderungen dort machen, nicht in den KiCad-Dateien, sonst gehen sie beim nächsten Lauf verloren. Läuft mit dem Python von KiCad (bringt `pcbnew` mit) und Freerouting (`%LOCALAPPDATA%\Freerouting\freerouting.exe`, Pfad über `FREEROUTING`):

```powershell
& "C:\Program Files\KiCad\10.0\bin\python.exe" tools\scripts\kicad_build.py             # alles: Schaltplan, Platine, Routing, fab/
& "C:\Program Files\KiCad\10.0\bin\python.exe" tools\scripts\kicad_build.py --sch-only  # nur Schaltplan
& "C:\Program Files\KiCad\10.0\bin\python.exe" tools\scripts\kicad_build.py --fab-only  # nur Fertigungsdaten
uv run pytest tests/tools/test_kicad_board.py                                             # Prüfung inkl. ERC/DRC
```

Routing: Zuerst bekommt jedes GND-Pad der kleinen Bauteile ein eigenes Via mit kurzem, gesperrtem Stich zur B.Cu-Fläche (wie im Handlayout; nachträgliches Stitching ließ in engen Ecken GND-Inseln übrig). Dann verlegt Freerouting alle Signale (GND als Fläche auf beiden Lagen), die Signale werden fixiert und GND als Netz nachgeroutet; danach GND-Flächen auf beiden Lagen und Stitching-Vias, bis keine Verbindung mehr offen ist. Freerouting liefert bei gleicher Eingabe fast dasselbe Ergebnis; jeder der bis zu sechs Versuche (`ROUTE_ATTEMPTS`) verschiebt daher die bevorzugte Richtung der Pad-Vias leicht, das beste Ergebnis bleibt. Das Layout ist ein funktionierender Vorschlag, nicht das Original-Layout. DRC: keine Fehler; Warnungen nur für Bestückungsdruck (Referenztexte auf der kleinen Platine) und einzelne kurze Leiterbahnstiche.

## Koordinaten und Mechanik

KiCad x = Gehäuse-x + 100, KiCad y = 100 − Gehäuse-y (Gehäusekoordinaten wie in `../README.md`, USB bei −x). Hilfs- und Rasterursprung liegen auf dem Gehäuse-Nullpunkt.

| Merkmal | Lage (Gehäusekoordinaten) | Quelle |
|---|---|---|
| Platinenumriss | x −20,8 … 16,2, y −10,4 … 12,4 | Scan; 0,15 mm Spiel zu Wänden, Anschlag und Eckführung im Gehäuse |
| USB-C (GT-USB-7010ASV) | Mitte y = 7,0, Steckgesicht 0,4 mm über der Kante | Scan, Gehäuseausschnitt y 2,3 … 11,7 |
| ESP32-C3-MINI-1 | Körper x −11,9 … 4,7, y −3,4 … 9,8, Antenne zur USB-Seite | Scan (Abschirmblech) |
| Mikrofone U4/U5 | Schallloch x −16,7 bzw. 14,1, y ≈ −9,0 (Unterseite) | Gehäuseschlitze `Mikro1/2_Schlitz` |
| Lötpads J2 (Akku, Taster) | x 14,4, y 5,4 … −2,2, Raster 2,54, Bohrung 1,0 mm | Annahme (Lage auf dem Original nicht vermessen) |
| Sperrflächen | keine Bauteile unter `Niederhalter_B` (x −11 … −8), `Niederhalter_C` (x 13 … 16) an der Kante +y und unter `Niederhalter_USB_Seite` (x < −19,55, y < 1,6) | Gehäuse-CAD |

Alle Bauteile sitzen oben; unten liegt der Akku. Passive Bauteile sind sinnvoll neu platziert, ihre Lage auf dem Original wurde nicht vermessen.

## Annahmen

- Bauteilwerte ohne Quelle (im Feld `Note` und in der BOM markiert): R9 (PROG) 10 k → 100 mA Ladestrom (passt zur Akkuschätzung der Firmware, **am Board prüfen**, REVIEW.md A2), U7 AP2112K-3.3 oder ME6211C33, C1/C3/C4/C5 10 µF, C11 1 µF, C6–C10 100 nF.
- ESP32-C3-MINI-1: Land Pattern wie ESP32-C6-MINI-1 aus der KiCad-Bibliothek (gleiches Gehäuse 13,2 × 16,6 mm), GND-Pads 49–53 tragen alle die Nummer 49 (GND). Die von Espressif empfohlene Antennen-Freifläche hat schon das Original nicht (USB-C neben der Antenne); unter dem Antennenteil des Moduls ist auf beiden Lagen kein Kupfer.
- Footprint der USB-C-Buchse aus der KiCad-Bibliothek (`G-Switch_GT-USB-7010ASV`); deren NPTH-Zapfen liegt 0,19 mm neben den GND-Pads, daher Loch-Freiraum 0,15 mm in den Regeln.
- Lage der Passiven und von J2 ist frei gewählt (Abblock-Kondensatoren direkt an den Versorgungspins, REVIEW.md A6), nicht vom Original vermessen.

## Review

`REVIEW.md` enthält das Elektronik-Review: behobene Rekonstruktionsfehler (A), Empfehlungen für eine Revision V4 (B), Hinweise für Firmware und Betrieb (C) und die Punkte, die nur am echten Board prüfbar sind.
