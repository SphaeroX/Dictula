# Task_32: Hardware V2 – Schaltplan mit Elektronik-Review

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_32.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Ein vollständiger, geprüfter KiCad-Schaltplan der Hardware V2 nach dem abgenommenen Konzept, mit Bauteilwerten und LCSC-Nummern, und ein unabhängiges Elektronik-Review.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_30 (Konzept-Abnahme) archiviert. Task_31 (Machbarkeitstest) ist entfallen (Nutzer, E6).
- **Grundlagen:** `docs/hardware/v2/README.md` (Konzept, Pin-Entwurf, Stückliste), `docs/research/Task_29-hardware-v2-bauteile.md`, Review V1 `docs/hardware/kicad/REVIEW.md` Teil B (Empfehlungen umsetzen, soweit sinnvoll).
- **Vorbild:** Task_25: KiCad-Projekt wird vollständig von einem Skript erzeugt (`tools/scripts/kicad_build.py`, Erkenntnisse in `Roadmap/Archiv/Task_25.md`). Für V2 ein eigenes Skript oder eine Board-Variante desselben Skripts; V1 darf sich dabei nicht ändern.

## Umfang

**Gehört dazu:**

- KiCad-10-Projekt unter `docs/hardware/v2/kicad/`, Schaltplan erzeugt per Skript; Projektbibliothek für Teile ohne KiCad-Standard (z. B. IM73D122, SD-NAND, BQ25185, EVPAKE31A, Motor, Seiten-LED).
- Offene Punkte aus der Research klären: K5 (BQ25185 Ship-Mode, Taster-Eingang), K6 (USB-C CB0.8 Höhe/Beine), Pinliste und Straps des ESP32-C6-MINI-1, Land Pattern des SD-NAND (6 × 8 vs. 6,2 × 8), Gate-RC des SD-Lastschalters.
- Pinbelegung final in `docs/hardware/v2/README.md`.
- Rückfall für Risiko K1 (Stereo-PDM ohne Vorab-Test): Testpads an PDM-Takt und -Daten, 0-Ω-Option (unbestückt) für eine eigene Datenleitung von Mikrofon 2.
- RGB-LED XL-1615RGBC-RF als einziges Bauteil auf der Front (Entscheidung E4).
- Review durch einen unabhängigen Subagenten (wie Task_25), Befunde in `docs/hardware/v2/kicad/REVIEW.md`, sinnvolle Punkte eingearbeitet.

**Gehört nicht dazu:**

- Layout (Task_33).

## Tests

- pytest (`tests/tools/test_kicad_v2.py`): jedes Bauteil hat eine LCSC-Nummer; Netz jedes Modulpins = Pinbelegung in der Doku; kein Strap-Pin treibt eine Last; Taster auf LP-GPIO; ERC ohne Fehler (übersprungen, wenn KiCad fehlt).
- V1-Tests (`tests/tools/test_kicad_board.py`) bleiben grün.

## Akzeptanzkriterien

- ERC ohne Fehler, Review dokumentiert, Doku aktuell (`docs/hardware/v2/README.md`, `docs/testing.md`).

## Notizen zu diesem Task

- Erledigt 2026-12-15. Schaltplan `docs/hardware/v2/kicad/dictula_v2.kicad_sch` aus `tools/scripts/kicad_build_v2.py` (nutzt die Helfer von `kicad_build.py`, V1 unverändert, V1-Tests grün). ERC 0 Meldungen. 28 Tests in `tests/tools/test_kicad_v2.py` (1 übersprungen: KiCad-Bibliotheks-Footprint).
- Footprints der JLCPCB-Teile aus den EasyEDA-Daten (`tools/scripts/easyeda_import.py`, Cache `docs/hardware/v2/kicad/build/easyeda/`, nicht eingecheckt). Kein neues Paket nötig (nur urllib).
- Offene Punkte der Research: K5 erledigt (Lagermodus über TS/MR-Testpad, Aufwecken per USB; BUVLO 3,0 V als Tiefentladeschutz). K6: USB-C CB0.8 braucht einen Platinenausschnitt 9,24 × 6,53 mm an der Unterkante (EasyEDA-Umriss), Schirmbeine als 4 durchkontaktierte Langlöcher. SD-NAND: EasyEDA-Land-Pattern (Pads ±3,6 mm). Gate-RC 10 k / 100 nF.
- Review: `docs/hardware/v2/kicad/REVIEW.md` (unabhängiger Subagent), keine Fehler, Risiken R1/R2 umgesetzt, R4 per Datenblatt entkräftet, Umsetzungstabelle dort.
- Abweichung vom Konzept: Vibrationsmotor ersetzt durch Münzmotor LCM0720A3134F (C2895081) an Lötpads, weil der SMD-Motor 4,6 mm hoch ist (Maßzeichnung).

## Erkenntnisse für Folge-Agenten

- **Platz ist der Engpass (für Task_33):** Courtyard-Summe aller Teile außer Modul, USB-C und Testpads ≈ 230 mm² auf der Akkuseite gegen ≈ 270 mm² freie Fläche (Modul 234 mm², USB-C 103 mm², Antennenstreifen). Mit 2 Lagen und allen Teilen auf der Akkuseite nicht routbar. Vorschlag: 4 Lagen (In1 GND-Ebene), Testpads, LED-Vorwiderstände und unkritische 0402-Passive (Pull-ups, Teiler, Gate-RC, EN-RC) auf die Front unter das Modul, Frontdeckel mit ~0,6 mm Freiraum (Gerät ~10,5 mm statt 10 mm). Der Münzmotor klebt auf dem SD-NAND (0,75 mm + 2,1 mm ≤ 3,0 mm).
- Button: SW1 kollidiert sonst mit dem SD-NAND; Mitte ~1 mm höher als im Konzept (PCB y ≈ 15,4 mm) einplanen, Mikrofonlöcher 0,1 mm nach außen (Courtyard des Moduls).
- ERC-Falle bei selbst gebauten Symbolen: Ein `Datasheet` „~“ liest KiCad in Bibliothek und Schaltplan unterschiedlich → `lib_symbol_mismatch`. Leer lassen. Property-`hide` auf Property-Ebene (KiCad-10-Form), nicht in `effects`.
- EasyEDA-Daten: Der 3D-Körper (SVGNODE) liegt manchmal weit neben dem Land Pattern (AO3400A ~860 mm, RT9080 3,6 mm); der Konverter ignoriert ihn dann. Polygon-Pads (Mikrofon-Ring) brauchen den Anker im Kupfer, nicht in der Pad-Mitte (Schallloch).
- PDFs ohne Rasterizer: `uv run --no-project --with pymupdf python …` rendert Seiten zu PNG (nur Werkzeug, keine Projektabhängigkeit).
- LCSC: 18 k in 0402 ist nur Extended und nicht lagernd → 0603 Basic C25810. Der jlcsearch-Spiegel liefert bei Basic-Teilen keinen Lagerbestand.

