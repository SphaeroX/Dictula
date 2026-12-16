# Task_37: Hardware V2 – Bestellung und Inbetriebnahme

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_37.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Die bestellten V2-Platinen sind in Betrieb genommen und vermessen: Versorgung, Laden, Ruhestrom, Aufnahme mit beiden Mikrofonen, SD-NAND inklusive Stromausfall, BLE-Reichweite, Vibration, LED. Abweichungen sind dokumentiert, Kennzahlen in `docs/hardware/v2/README.md` sind gemessen statt gerechnet.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_33 bis Task_36 archiviert; Platinen beim Nutzer (Bestellung nach Task_33 möglich, Lieferzeit ~2 Wochen).
- **Vorbild:** `docs/hardware/bring-up.md` (V1), `docs/test-checklist.md`.
- **Firmware-Prüfungen:** `docs/test-checklist.md`, Abschnitt 7 (Task_35: PDM-Kanäle und Bitreihenfolge per Kconfig `DICTULA_PDM_LSB_FIRST`, Takt 768 kHz/1,536 MHz, Akku-ADC gegen Multimeter, Laden, Deep-Sleep-Strom ~17 µA, Motor nur nach dem Loslassen, RGB-LED).
- **Risiken:** K1 (Stereo-PDM am C6, ohne Vorab-Test; Rückfall: 0-Ω-Option für getrennte Datenleitung oder Mono), K2 (MLC und Stromausfall), K3 (Antenne), K7 (Motor → Mikrofon).

## Umfang

**Gehört dazu:**

- Bring-up-Checkliste `docs/hardware/v2/bring-up.md` (Sichtprüfung, Spannungen, Flashen, jedes Peripherieteil einzeln), Prüfpunkte für den Nutzer in `docs/test-checklist.md`.
- Gehäuse V3 drucken und Passprobe (`docs/test-checklist.md` Abschnitt 6, aus Task_34), vor allem Tasterzunge (`taster_luft`) und Dichtringe; Layout-Review-Punkte R2 (Antenne/Mikrofone) und H12 (Tombstoning an 0402) beobachten.
- Auswertung der Messungen; Kennzahlen und Akkumodell aktualisieren; Befunde für eine Revision sammeln.

**Gehört nicht dazu:**

- Neue Platinenrevision (eigener Task bei Bedarf).

## Tests

- HIL-Tests unter `tests/hil/` für die per USB prüfbaren Punkte (Aufnahme, Speicher, Akkuspannung); Hörprobe und Messungen durch den Nutzer, im Task protokolliert.

## Akzeptanzkriterien

- Alle Punkte der Bring-up-Checkliste abgehakt oder als Befund dokumentiert; Kennzahlen gemessen.

## Notizen zu diesem Task

- 2026-12-16 (Vorbereitung, ohne Platine): `docs/hardware/v2/bring-up.md` mit sieben Stufen (Sicht, Versorgung am Netzteil, Flashen, Peripherie einzeln, Aufnahme/Speicher/Stromausfall, Strom, Gehäuse), Verweise auf `docs/test-checklist.md` 6 und 7 (7.11–7.15 aus Task_36 neu). HIL-Tests `tests/hil/test_v2_bringup.py` (6 Tests, ohne `DICTULA_HIL_PORT` übersprungen, nicht im Standardlauf). Bestellen tut der Nutzer selbst (Anleitung im V2-README, Abschnitt Bestellung bei JLCPCB). Offen bis zur Lieferung: alle Messungen, Kennzahlen, Befunde; der Task bleibt `RUN_`.

## Erkenntnisse für Folge-Agenten
