# Task_33: Hardware V2 – Layout und Fertigungsdaten für JLCPCB

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_33.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Platine V2 (4 Lagen, 0,8 mm; Bauteile auf der Akkuseite, auf der Front nur flache Teile: RGB-LED, 0402-Passive, Testpads; Begründung Task_32) ist platziert und geroutet, DRC-sauber, und die Fertigungsdaten für die JLCPCB-Standard-Bestückung (beidseitig) liegen bereit. Danach kann der Nutzer bestellen.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_32 archiviert (Erkenntnisse dort: Flächenbilanz, Button ~1 mm höher, Münzmotor auf dem SD-NAND, USB-C-Ausschnitt 9,24 × 6,53 mm).
- **Mechanik aus dem Konzept:** Platinenmaß (~22 × 33 mm), Akku-Footprint 402025, Antennenende des Moduls über den Akku hinaus (keine Kupferflächen/Bauteile darunter und davor), Mikrofonlöcher 0,8 mm mit geschlossenem GND-Ring, Taster an der rechten Seitenkante auf halber Höhe, RGB-LED auf der Front, Motor mit überstehender Unwucht am Ende gegenüber den Mikrofonen, USB-C versenkt an der Unterkante, Testpads (BOOT, EN, 3V3, SYS, BAT, VBUS, GND, UART-TX).
- **JLCPCB-Regeln:** Research Abschnitt 8. Standard-Bestückung beidseitig: Nutzen ≥ 70 × 70 mm mit Rändern und drei Passermarken je Seite (selbst erzeugt oder Option „Panel by JLCPCB“); 0402 als kleinste Bauform beibehalten.

## Umfang

**Gehört dazu:**

- Platzierung und Routing per Skript (wie V1), GND-Flächen, Stitching.
- Fertigungsdaten unter `docs/hardware/v2/kicad/fab/`: Nutzen, Gerber + Bohrdaten, BOM und CPL (beide Seiten) im JLCPCB-Format mit LCSC-Nummern, STEP, PDFs.
- Review durch Subagenten (Layout, Antenne, Akustik, Fertigbarkeit), Befunde eingearbeitet.
- Bestellanleitung (Optionen bei JLCPCB, Bauteilprüfung vor der Bestellung) in `docs/hardware/v2/README.md`.

**Gehört nicht dazu:**

- Bestellung selbst (Nutzer), Gehäuse (Task_34).

## Tests

- pytest: Umriss = Konzeptmaß; hohe Teile (ICs, Modul, Mikrofone, USB-C, Taster, Quarz) auf F.Cu, auf B.Cu nur Teile ≤ 0,6 mm; Mikrofonlöcher unter den Mikrofon-Ports; keine Bauteile/Kupfer im Antennenbereich; Akku-Footprint frei von Bauteilen über der Zielhöhe; BOM/CPL vollständig mit LCSC-Nummern; DRC ohne Fehler.

## Akzeptanzkriterien

- DRC ohne Fehler, Fertigungsdaten erzeugt, Review dokumentiert; der Nutzer kann mit der Anleitung bestellen.

## Notizen zu diesem Task

- 2026-12-15: Platine 22 × 33 mm, 4 Lagen, 0,8 mm, beidseitig bestückt, erzeugt vollständig mit `tools/scripts/kicad_build_v2.py` (Schaltplan → ERC → Platzierung → Vorverlegung → Freerouting → Flächen → Fertigungsdaten). Tests: `tests/tools/test_kicad_v2.py` (Umriss, Seiten, Höhen, Antennenfreiraum, Mikrofonlöcher, Taster, DRC mit Schaltplan-Parität, BOM/CPL/Gerber, Layout-Review-Punkte).
- Unabhängiges Layout-Review per Subagent: `docs/hardware/v2/kicad/REVIEW_LAYOUT.md`. Eingearbeitet: In1 als reine GND-Ebene, 3V3/SYS als 0,4-mm-Bahnen auf In2, 10 µF am Modulpin (C2), GND-Stitching und Vias für GND-Inseln, kein Via in Pads, D2 neben den Motorpads, +/−-Beschriftung, Wärmefalle BT2, Sperrfläche unter dem Quarz, Netzklasse GND in der Projektdatei, Bestellhinweis gefräster Nutzen.
- Bestellanleitung: `docs/hardware/v2/README.md`, Abschnitt „Bestellung bei JLCPCB“. Bestellt wird vom Nutzer, nicht vom Agenten.

## Erkenntnisse für Folge-Agenten

- pcbnew: `board.Add(fp)` vor `fp.Flip()`, sonst Absturz. Projekt-Netzklassen wirken im selben Prozess nicht nach `write_project`; Regeln auf dem Board selbst setzen (`apply_rules`).
- Freerouting: mit 0,15 mm Abstand routen und danach die Regel auf 0,127 mm setzen, sonst meldet KiCad Abstandsfehler; feste Vias ≥ 0,5 mm vom Rand. Ergebnis schwankt von Lauf zu Lauf, darum mehrere Versuche (`V2_ROUTE_ATTEMPTS`), der beste wird behalten.
- Eine GND-Ebene auf In1 bleibt nur frei, wenn die Zone schon vor dem DSN-Export existiert und die Lage als Power-Lage markiert ist.
- Die Höhen der EasyEDA-Teile stehen in `HEIGHT_MM` im Test; das STEP enthält viele Bauteile ohne 3D-Modell. Für das Gehäuse (Task_34) die Höhentabelle nutzen.
