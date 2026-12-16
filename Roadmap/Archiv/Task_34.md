# Task_34: Hardware V2 – Gehäuse V3

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_34.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Ein druckbares Gehäuse für Platine V2 und Akku: so klein wie möglich, Mikrofonkanäle mit Dichtringen, Tasterstößel rechts auf halber Höhe, Fenster für die RGB-LED auf der Front, USB-C-Öffnung, Akkufach 402025, montierbar ohne Stützstrukturen.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_33 archiviert (STEP der bestückten Platine).
- **Vorbild:** Gehäuse V2 (`docs/hardware/README.md`, SolidCraft-Datei mit Parametern, Passprüfung gegen Scan). 0,6-mm-Düse beim Nutzer.
- **Akustik-Regeln:** Research Abschnitt 2 (Kanal kurz und weit, geschlossener Dichtring, Kantenradius ≥ 2 mm gegen Wind).

## Umfang

**Gehört dazu:**

- SolidCraft-Modell mit Parametern unter `docs/hardware/v2/mechanics/`, STL/3MF/STEP, Ansichten und Schnitte.
- Passprüfung gegen das Platinen-STEP und die Akkuabmessungen (Kollisionen, Spiel).
- Montageanleitung in `docs/hardware/v2/README.md`.

**Gehört nicht dazu:**

- Spritzguss, Serienwerkzeug.

## Tests

- Rechnerische Passprüfung (keine Kollision Platine/Akku/Gehäuse, Mikrofonkanal deckt das Platinenloch, Stößel trifft den Taster mit Spiel). Druck und Passprobe durch den Nutzer in `docs/test-checklist.md`.

## Akzeptanzkriterien

- Druckdateien und Doku vorhanden; Passprüfung ohne Kollision.

## Notizen zu diesem Task

- 2026-12-15: Gehäuse V3 in SolidCraft, zwei Teile (Schale mit Front, Rückdeckel mit Steg), 24,7 × 35,7 × 10,95 mm. Dateien unter `docs/hardware/v2/mechanics/`, Beschreibung und Montage im V2-README („Gehäuse V3“), Passprobe für den Nutzer in `docs/test-checklist.md` Abschnitt 6.
- Passprüfung `tests/tools/test_case_v2.py` (8 Tests): Strahltest Punkt-im-Netz gegen das Einbaulage-STL, Bauteile aus den Courtyards der KiCad-Platine (um 0,15 mm auf den Körper verkleinert) mit den Höhen aus `HEIGHT_MM`.
- Taster: statt Kappe eine federnde Zunge in der Seitenwand (EVPAKE31A hat nur 0,12 mm Hub, Stößel 0,305 mm über der Kante). Luft `taster_luft` = 0,03 mm; im Bring-up prüfen, ggf. Parameter anpassen und neu exportieren.
- Mikrofone: Kanal Ø 1,0 mm durch Front und Dichtring, Dichtring liegt auf der kupferfreien Ringfläche der Platine.
- Reihenfolge: Das Gehäuse entstand, während der letzte Routinglauf von Task_33 rechnete; Platzierung und Umriss standen zu dem Zeitpunkt fest.

## Erkenntnisse für Folge-Agenten

- SolidCraft-MCP (headless) speichert und exportiert nur in seinen Temp-Ordner (`%LOCALAPPDATA%/Temp/solidcraft-mcp-*`); danach ins Repo kopieren. Zum Ändern `Gehaeuse_V3.sc` öffnen, Parameter ändern, STL `Gehaeuse_V3_Einbaulage.stl` und `Gehaeuse_V3_Druck.3mf` neu exportieren, Test laufen lassen.
- Punkt-im-Netz per Strahl: Prüfpunkte minimal versetzen, sonst zählen Strahlen genau auf Dreieckskanten doppelt.
- Das Platinen-STEP hat viele Teile ohne 3D-Körper; für Passprüfungen die KiCad-Daten nehmen.
