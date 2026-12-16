# Projektbild

> Wann lesen: wenn Ziel, Umfang oder Abgrenzung des Projekts unklar sind.

Die ausführliche, gepflegte Fassung von Ziel, Funktionen, Zielgruppe und Nicht-Zielen steht in [`Roadmap/README.md`](../Roadmap/README.md) (Abschnitt „Projektziel“). Diese Datei fasst nur zusammen und wird nicht parallel gepflegt.

## Ziel und Zielgruppe

Taschen-Diktiergerät (ESP32-C3, 2 MEMS-Mics, IMU, 16 MB Flash, 200 mAh) mit Android-Companion-App und Cloud-/Claude-Pipeline. Einzelnutzer: der Entwickler selbst.

## Kernfunktionen

- Push-to-talk-Aufnahme (1 s halten, konfigurierbar), Opus-komprimiert, stromausfallsicher gespeichert.
- Zwei wählbare Sleep-Modi für lange Standby-Zeit.
- Sync per BLE (und USB) mit Android-App, Transkription auf dem Handy (Deutsch).
- Upload nach Cloudflare R2, Verarbeitung durch eine Claude-Routine.
- OTA-Firmware-Updates.

## Nicht-Ziele

Siehe `Roadmap/README.md`: keine Änderungen an der gefertigten Platine V1 (eine Hardware V2 wird daneben geplant, `docs/hardware/v2/README.md`), kein iOS, kein Wi-Fi-Transfer (vorerst), keine Audioverarbeitung durch Claude, keine Mehrbenutzer-Funktionen.

## Rahmenbedingungen

- Hardware final (Unterlagen in `docs/hardware/`).
- Repository öffentlich → keine Secrets, keine echten Aufnahmen im Repo.
- Kein µA-Messgerät vorhanden (Stand 2026-12-02).

## Offene Entscheidungen

- R2-Zugriff der App: direkter Token oder Worker mit signierten URLs (Task_18).
- Aufgabe und Ergebnisablage der Claude-Routine (Task_18).
- ESP-IDF-Version (Task_03).

---
Pflege: Bei Änderungen an Zielen oder Umfang zuerst `Roadmap/README.md` und dann diese Datei aktualisieren.
