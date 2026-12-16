# Task_29: Hardware V2 – Anforderungen und Bauteilrecherche (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_29.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Für eine zweite Hardware-Generation (V2) stehen die Anforderungen fest, und jede Baugruppe hat eine begründete Bauteilwahl mit LCSC-Nummer, Preis und Verfügbarkeit bei JLCPCB. Dazu kommen ein Grobkonzept für Aufbau und Maße sowie eine Roadmap für Schaltplan, Layout, Gehäuse und Firmware. Gebaut wird in diesem Task nichts.

## Kontext & Abhängigkeiten

- **Nutzerwunsch (2026-12-15):** „Lass uns mal eine zweite Version der Hardware ausarbeiten. … 2 gute PDM-Mikrofone … auf der Frontseite … der Button nebendran auf der Seite … eine kleine Vibration … so klein wie möglich, dass wir einen passenden Akku … hinter der Platine … RGB-LED … so günstig und so klein wie möglich, aber von der Qualität richtig sehr gut … Recherche und Planung ist A und O.“ Nachtrag: „vom Speicher her sollten wir halt auch viel Speicher haben. Zum Beispiel dieser ReSpeaker-Clip, der hat ja sogar 2 GB Onboard Storage.“
- **Reihenfolge:** Auf ausdrücklichen Wunsch des Nutzers vor Task_24 und Task_28 gezogen. Reine Recherche und Planung; keine Abhängigkeit zu den offenen Tasks.
- **V1 bleibt unverändert:** Die gefertigte Platine (V1, `docs/hardware/`) ist und bleibt final. V2 entsteht daneben unter `docs/hardware/v2/`; die Firmware soll später beide Platinen unterstützen.
- **Vorwissen:** Elektronik-Review V1, Teil B (Empfehlungen für eine Revision): `docs/hardware/kicad/REVIEW.md`. Kennzahlen und Firmware-Aufbau: `docs/architecture.md`.

## Research vorab

Aufarbeitung in `docs/research/Task_29-hardware-v2-bauteile.md`:

- Prozessor: PDM-RX-Unterstützung je ESP32-Variante (ESP-IDF), Schlafströme, Weckpins, Modul gegen nackten Chip, Portierungsaufwand von der C3-Firmware.
- PDM-Mikrofone: Top- oder Bottom-Port je nach Bestückungsseite, SNR, Strom, Preis, Akustik (Schallkanal, Abstand).
- Speicher im GB-Bereich: SD-NAND, SPI-NAND, eMMC; Ruhestrom, Schnittstelle, Folgen für das Log-Format.
- Energie und Bedienung: Lader mit Power-Path, LDO, Akkumessung, USB-C und ESD, Vibrationsmotor mit Treiber, RGB-LED, seitlicher Taster, Akkuformate.
- JLCPCB: Bestückungsoptionen (einseitig/beidseitig), Gebühren für Extended Parts, Lagenzahl, Mindestgrößen.
- Referenz: der vom Nutzer genannte ReSpeaker-Clip.

## Umfang

**Gehört dazu:**

- Research-Dokument (siehe oben) mit Quellen und Empfehlung je Baugruppe.
- `docs/hardware/v2/README.md`: Anforderungen, Grobkonzept (Bestückungsseite, Lage von Mikrofonen, Taster, LED, Motor, Akku), Ziel-Maße, vorläufige Stückliste, Pinbelegungs-Entwurf, offene Entscheidungen.
- Folge-Tasks in `Roadmap/Tasks/` für Konzept-Abnahme, Schaltplan, Layout, Gehäuse und Firmware.
- Doku-Verweise: `docs/hardware/README.md`, `AGENTS.md` (Grenze „Hardware final“ gilt für V1), `Roadmap/README.md`.

**Gehört nicht dazu:**

- Schaltplan, Layout, Bestellung, Firmware-Code.

## Tests

Reiner Research- und Planungs-Task ohne Code; es entstehen keine Tests. Die Folge-Tasks legen ihre Tests fest (Schaltplan/Layout: pytest + ERC/DRC wie in Task_25; Firmware: Unity/CTest).

## Akzeptanzkriterien

- Jede Baugruppe hat eine Empfehlung mit Begründung, LCSC-Nummer und Preis bzw. einen klaren Hinweis, was noch nicht verifiziert ist.
- Grobkonzept mit Ziel-Maßen und Akku liegt in `docs/hardware/v2/README.md`.
- Offene Entscheidungen für den Nutzer sind gesammelt.
- Folge-Tasks sind angelegt.

## Notizen zu diesem Task

- **2026-12-15, Ablauf:** Arbeitszweig `hardware-v2` angelegt (V1 bleibt in `docs/hardware/`, V2 daneben unter `docs/hardware/v2/`; beide sollen später in `main`, die Firmware unterstützt beide Boards). Vier parallele Recherche-Subagenten: Prozessor, Mikrofone + ReSpeaker Clip, Speicher + JLCPCB-Fertigung, Energie/Bedienung. Die lokale JLCPCB-Datenbank des KiCad-MCP war gesperrt; Preise und Bestände stammen aus dem JLCPCB-Katalogspiegel `jlcsearch.tscircuit.com` und LCSC-Seiten (Momentaufnahme).
- **Ergebnis:** `docs/research/Task_29-hardware-v2-bauteile.md` (Empfehlung je Baugruppe mit LCSC-Nummer und Quellen, Risiken K1–K7), `docs/hardware/v2/README.md` (Anforderungen R1–R11, Grobkonzept, Lageplan, Stückliste ~16 $/Gerät, Pin-Entwurf, Strombudget, offene Entscheidungen E1–E7), Folge-Tasks 30–37.
- **Kernentscheidungen (Empfehlung, Abnahme in Task_30):** ESP32-C6-MINI-1 + 32-kHz-Quarz; 2× IM73D122 Bottom-Port; Bauteile auf der Akkuseite, Front glatt (einseitige Economic-Bestückung); SD-NAND 4 GB mit Lastschalter; BQ25185 + RT9080; SMD-ERM-Motor; seitlich abstrahlende RGB-LED mit Lichtkante; EVPAKE31A seitlich; LiPo 402030; IMU entfällt.
- **Nachtrag 2026-12-15:** Der Nutzer hat E1–E7 beantwortet (Notizen in Task_30): Modul, RGB-LED auf der Front (statt seitlich → beidseitige Standard-Bestückung), Akku 402025 (statt 402030), SD-NAND 4 GB, 24 kbps, kein Machbarkeitstest (Task_31 entfallen). Maßgeblich ist `docs/hardware/v2/README.md`.
- **Doku:** `AGENTS.md` (Grenze „Hardware final“ gilt für V1, Verweis auf V2), `Roadmap/README.md`, `docs/architecture.md`, `docs/hardware/README.md`, `docs/project-brief.md`.

## Erkenntnisse für Folge-Agenten

- ESP32-C3/C5/C6 haben **kein Hardware-PDM→PCM** (nur Rohmodus); nur der S3 hat es. Rohes Stereo-PDM auf einer Leitung am C6 ist unbewiesen → Task_31 vor dem Schaltplan.
- Gute PDM-Mikrofone (≥ 68 dB) gibt es bei JLCPCB nur als Bottom-Port. Darum Front = blanke Platinenseite.
- JLCPCB Economic bestückt nur **eine** Seite, BGA erst ab 0,5 mm Raster; Standard verlangt 70 × 70 mm Mindestgröße (Nutzen) und kostet ~3–6× Einrichtung. Deshalb WSON-Lader statt BQ25180 (BGA).
- Ohne 32,768-kHz-Quarz zieht BLE im Light Sleep 2,3–3,3 mA auf jedem ESP32; mit Quarz am C6 ~34 µA.
- Adressierbare RGB-LEDs (WS2812/SK6805) ziehen auch aus 0,35–0,6 mA: für ein Gerät mit Wochen Standby ungeeignet.
- SD-NAND braucht einen Lastschalter (130–250 µA Ruhestrom) und ein neues Log-Format (keine Bitlöschungen); FAT wird bewusst vermieden.
- Preise/Bestände schwanken stark; der Katalogspiegel `https://jlcsearch.tscircuit.com/components/list.json?search=<Teil>` liefert LCSC-Nummer, Bestand, Preisstaffel und Basic/Extended ohne Anmeldung.
