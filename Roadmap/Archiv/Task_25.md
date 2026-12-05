# Task_25: KiCad-Projekt der Platine rekonstruieren (Schaltplan + PCB) mit Elektronik-Review

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_25.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Die Original-EasyEDA-Dateien der Platine („Diktiergerät V3“) sind verloren. Es entsteht ein vollständiges KiCad-Projekt (Schaltplan, Platine, Fertigungsdaten), das elektrisch dem gefertigten Board entspricht und mechanisch ins Gehäuse V2 passt. Danach prüft ein unabhängiger Review-Agent (Fable 5.2) die gesamte Elektronik und ergänzt Fehlendes.

## Kontext & Abhängigkeiten

- **Nutzerwunsch (2026-12-05):** „Ich habe die originalen PCB- und Schaltplandateien nicht mehr … erstell das in KiCad … auch von der Größe her, dass sie nachher ins Gehäuse passt … danach ein Review mit einem Sub-Agent Fable 5.2, der die ganze Elektronik prüft und ergänzt.“
- **Reihenfolge:** Auf ausdrücklichen Wunsch des Nutzers vor Task_24 gezogen (Task_24 ist noch nicht begonnen; reine Hardware-Doku, keine Abhängigkeit).
- **Quellen:** `docs/hardware/schematic.png` (Schaltplan V3), Pinout in `docs/architecture.md`, Platinen-Scan `docs/hardware/mechanics/platine.stl.scanruler`, Gehäuse V2 `docs/hardware/mechanics/Gehaeuse_V2.sc` (Auflagen, Niederhalter, Schlitze).
- Hardware ist final (`AGENTS.md`): Die Rekonstruktion bildet den Ist-Stand ab. Review-Ergebnisse, die eine Änderung bräuchten, werden als Befund für eine künftige Revision dokumentiert, nicht als Änderung am Ist-Stand.

## Umfang

**Gehört dazu:**

- KiCad-10-Projekt unter `docs/hardware/kicad/` (Schaltplan, Platine, projektlokale Bibliotheken für ESP32-C3-MINI-1 und TP4054).
- Platinenumriss und Lage von USB-C, Modul, Mikrofonen und Lötpads aus Scan und Gehäuse-CAD; Freiflächen für Auflagen und Niederhalter.
- Routing (2 Lagen), ERC/DRC sauber, Gerber/Bohrdaten/BOM/Bestückungsdaten.
- Generator-Skript `tools/scripts/kicad_build.py` (reproduzierbar), Test `tests/tools/test_kicad_board.py`.
- Review durch Fable-5.2-Subagent, Befunde dokumentiert, sinnvolle Ergänzungen eingearbeitet.

**Gehört nicht dazu:**

- Neue Platinenrevision fertigen; Firmware-Änderungen.

## Tests

- pytest: Umriss 37,0 × 22,8 mm, Netzzuordnung der Modulpins = Pinout in `docs/architecture.md`, Mikrofon-Schalllöcher unter den Gehäuseschlitzen, USB-C mittig zum Gehäuseausschnitt, keine Bauteile unter den Niederhaltern.
- ERC und DRC mit `kicad-cli` ohne Fehler (übersprungen, wenn KiCad fehlt).

## Akzeptanzkriterien

- KiCad-Projekt öffnet, ERC/DRC ohne Fehler, Fertigungsdaten erzeugt.
- Review-Befunde in `docs/hardware/kicad/REVIEW.md`.
- `docs/hardware/README.md` aktualisiert.

## Notizen zu diesem Task

- **2026-12-05, Ergebnis:** KiCad-10-Projekt unter `docs/hardware/kicad/`, komplett erzeugt von `tools/scripts/kicad_build.py` (Netzliste `PARTS`, Platzierung `PLACE`, Projektbibliothek, Routing über Freerouting 2.5, Fertigungsdaten nach `fab/`). ERC: 0 Fehler (3 Warnungen: bidirektionale Pins an Power). DRC mit Schaltplan-Parität: 0 Fehler, 0 offene Verbindungen; Warnungen nur für Bestückungsdruck und einen 0,18-mm-Leiterbahnstich. `tests/tools/test_kicad_board.py`: 11 Tests grün (u. a. Umriss, Modul-Pinout, Peripherie-Netze, Schalllöcher über den Gehäuseschlitzen, USB-C im Ausschnitt, Niederhalter frei, Abblock-Kondensatoren, ERC, DRC).
- **Mechanik:** Umriss x −20,8 … 16,2, y −10,4 … 12,4 (Gehäusekoordinaten) aus Scan und Gehäuse V2; Modul-, USB- und Mikrofonlage aus dem Scan. Passive Bauteile und J2 frei platziert (Original nicht vermessen).
- **Review (Fable 5.2, `docs/hardware/kicad/REVIEW.md`):** Netzliste Pin für Pin bestätigt. Eingearbeitet (TDD): A1 Eck-GND-Pads 50–53 des Moduls hatten kein Netz → Pads heißen jetzt 49 (`test_every_copper_pad_has_a_net`); A6 Abblock-Kondensatoren an die Versorgungspins (`test_decoupling_caps_sit_at_their_supply_pins`; dafür J2 1,8 mm nach +y, R2/R3 senkrecht). A2–A4 (R9, LDO-Typ, Kondensatorwerte) im Feld `Note` und in der BOM als Annahme markiert. Teil B (Revision V4) und C (Firmware/Betrieb) nur dokumentiert, nicht umgesetzt (Hardware final, Firmware außerhalb des Umfangs).
- **Doku:** `docs/hardware/kicad/README.md` und `REVIEW.md` neu; `docs/hardware/README.md`, `docs/architecture.md` (Ordner, Hinweis LR-Pulldown bei den Kennzahlen), `docs/testing.md`, `docs/test-checklist.md` (Abschnitt 5: Platine nachmessen), `.gitignore` (KiCad-Hilfsdateien).
- **Offen beim Nutzer:** `docs/test-checklist.md` Abschnitt 5, vor allem 5.1 (R9 ablesen, sicherheitsrelevant) und 5.4 (Ruhestrom).

## Erkenntnisse für Folge-Agenten

- Nie die KiCad-Dateien von Hand ändern: Alles kommt aus `kicad_build.py` (mit dem Python von KiCad starten, `pcbnew` ist dort dabei). `--sch-only` und `--fab-only` laufen in Sekunden, der volle Lauf mit Routing braucht ~1,5 min je Versuch.
- Freerouting verlegt bei gleicher Eingabe fast gleich; Wiederholungen ohne Variation bringen nichts. Deshalb variiert jeder Versuch die Richtung der GND-Pad-Vias. Nach Platzierungsänderungen kann ein Netz offen bleiben: `ROUTE_ATTEMPTS` erhöhen oder die Platzierung entzerren (rechts oben um U3/C8/R2/R3 ist es eng).
- GND: Pad-Vias **vor** dem Routing setzen (`gnd_pad_vias`). Stitching nach dem Routing allein ließ in engen Ecken Inseln übrig, weil Signale dort beide Lagen belegt hatten. Diagnose: `kicad-cli pcb drc` zeigt Zonen-Inseln nur als „Zone [GND]“ ohne Pad; eine Union-Find über Füllflächen, Vias und Pads findet die Pads.
- Die Bibliothek des ESP32-C6-MINI-1 passt maßlich zum C3-MINI-1, ihr Courtyard enthält aber Espressifs 15-mm-Antennenfreiraum; der wird im Skript auf den Modulkörper gekürzt. Der Modulkörper liegt nicht mittig zum Footprint-Ursprung (lokal y −10,75 … 5,85).
- Netznamen ohne „/“: Im Schaltplan sitzen globale Labels an jedem Pin. Sonst passen die Netze von Platine und Schaltplan bei der Paritätsprüfung nicht zusammen.
- Review-Befund C1 (≈ 33 µA durch den LR-Pulldown von U5) ist gerechnet. Kennzahlen und `BM_CURRENT_UA` erst nach einer Messung ändern.
