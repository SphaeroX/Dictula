# Task_30: Hardware V2 – Konzept-Abnahme (Abnahme)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_30.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

**Typ: Design-Abnahme**

## Ziel

Der Nutzer nimmt das Grobkonzept der Hardware V2 anhand einer maßstäblichen Zeichnung ab: Aufbau, Maße, Akku, Lage von Mikrofonen, Taster, LED, Motor und USB-C. Die Entscheidungen E1–E7 stehen bereits (`docs/hardware/v2/README.md`, Abschnitt „Entscheidungen“). Erst nach der Abnahme beginnt der Schaltplan.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_29 archiviert (Research `docs/research/Task_29-hardware-v2-bauteile.md`, Konzept `docs/hardware/v2/README.md`).
- **Regeln:** `Roadmap/AGENTS.md`, Abschnitt 6 (Design-Abnahme): Abnahme ersetzt Tests; nie selbst für abgenommen erklären.

## Umfang

**Gehört dazu:**

- Artefakt (Artifact-Tool, sonst HTML unter `docs/design/`) mit maßstäblichen Ansichten: Front, Seite mit Taster, Schnitt durch den Schichtaufbau (Frontdeckel, Platine, Bauteile, Akku, Rückdeckel), Lage der Antenne über dem Akkuende, Mikrofonlöcher, Lichtkante, USB-C.
- Die Zeichnung setzt die Entscheidungen um: Modul ESP32-C6-MINI-1, Akku 402025, Taster rechts auf halber Höhe, RGB-LED auf der Front mit Fenster, SD-NAND 4 GB.
- Änderungswünsche des Nutzers in Zeichnung, `docs/hardware/v2/README.md` und Folge-Tasks übernehmen.

**Gehört nicht dazu:**

- Schaltplan, Layout, Gehäuse-CAD.

## Tests

Keine; die ausdrückliche Abnahme des Nutzers ersetzt das Testing.

## Akzeptanzkriterien

- Nutzer hat das Konzept ausdrücklich abgenommen (Datum, Link, Zitat im Abschnitt „Abnahme“).
- Link und Stand in `Roadmap/README.md` unter „Design-Referenz“.

## Abnahme

- **Abgenommen am 2026-12-15** vom Nutzer, im Chat: „Ja, abgenommen“. Artefakt: https://claude.ai/artifact/K6eDV4W39eebmxGMYBJyF6 (Version 1797355991-06c2). Keine Änderungswünsche.

## Notizen zu diesem Task

- **2026-12-15, Konzeptzeichnung erstellt:** Claude-Design-Artefakt „Dictula Hardware V2 – Konzept“ (https://claude.ai/artifact/K6eDV4W39eebmxGMYBJyF6), Dictula-Designsystem. Inhalt: Front, Rückseite ohne Akku (Bauteillage, Akku-Umriss), Längsschnitt mit Schichtfolge, Größenvergleich mit V1, Entscheidungen E1–E7, Abnahmeliste. Maßstab 12 bzw. 16 bzw. 8 px je mm. Am selben Tag abgenommen.

- **2026-12-15, Entscheidungen E1–E7 (Nutzer, im Chat nach Task_29):** „1. modul 2. wähle du den passenden 3. taster rechts aber eigentlich egal wil ich es über kopf halten kann 4. front 5. speicehr wähle du das es ausreichend ist und paltz spart 6. nein 7. wähle du“. Vom Agenten gewählt: Akku 402025 (~150 mAh), SD-NAND 4 GB (gleicher Footprint wie kleinere Größen), Opus 24 kbps. Eingetragen in `docs/hardware/v2/README.md`. Folge: Task_31 (Machbarkeitstest) entfällt; Standard-Bestückung beidseitig wegen der Front-LED.

## Erkenntnisse für Folge-Agenten

- Verbindlich für Task_32/33: Mikrofone oben links/rechts (Zentren 4 mm und 21 mm von links, 9 mm von oben, 17 mm Abstand), Antennenende oben frei (~5 mm), Taster rechts (Front) bei 16,5–19,5 mm, RGB-LED auf der Front mittig bei 24 mm von oben, USB-C mittig unten, Akku 20 × 25 mm ab 9,5 mm von oben. Koordinaten bezogen auf das Gehäuse 25 × 36 mm (Wand 1,5 mm, Platine 22 × 33 mm).
- Die Bauteillage auf der Rückseite (SD-NAND links, Lader/LDO Mitte, Motor rechts unten) ist ein Vorschlag, kein Muss; der Motor-Footprint ist noch zu prüfen (Maße geschätzt).
- USB-C mit Mid-Mount (CB0.8) ragt in den Frontdeckel: im Layout und in Task_34 die Höhe prüfen.
