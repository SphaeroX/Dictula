# Task_28: Stimme isolieren und Rauschen entfernen vor der Transkription (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_28.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.


## Ziel

Vor der Transkription in der App wird das Audio einer Notiz aufbereitet: Hintergrundrauschen (Wind, Verkehr, Lüfter, Stimmengewirr) wird unterdrückt, die Stimme des Sprechers bleibt erhalten. Das Transkript wird dadurch in lauter Umgebung besser. Die Originaldatei bleibt unverändert.

## Kontext & Abhängigkeiten

- **Voraussetzung:** keine; unabhängig von Task_24.
- **Nutzerwunsch (2026-12-05):** „können wir vor dem transkript noch stimmen isolieren und rauschen weg machen?“
- **Stand heute:** Die App dekodiert Ogg Opus (16 kHz mono) und transkribiert on-device mit `sherpa_onnx` (`app/lib/transcribe/sherpa_engine.dart`, `transcription_queue.dart`). Es gibt keine Vorverarbeitung. Auf dem Gerät läuft nur DSP für das Mikrofon (`dictula_core/audio_dsp`), kein Entrauschen.
- **Relevantes Vorwissen:** Abschnitte mit Piepton an den Segmentgrenzen (Task_26), denn die Entrauschung darf den Ton nicht ins Transkript tragen bzw. muss ihn vertragen. Pixel 11, Transkription im Isolate.

## Umfang

**Gehört dazu:**

- Ein Entrauschungs-/Sprachanreicherungsschritt in der App vor `transcribe…` (on-device, offline), bevorzugt über das vorhandene `sherpa_onnx` (Speech-Enhancement-Modelle wie GTCRN prüfen) ohne neue Abhängigkeit; Modell über den bestehenden Modellkatalog/Download.
- Einstellung „Rauschen vor dem Transkript entfernen“ (an/aus), Standard nach Research.
- Optional: bereinigte Fassung abspielbar (nur wenn billig), Original bleibt Quelle für Upload.

**Gehört nicht dazu:**

- Firmware-Änderungen (Rechenleistung des ESP32-C3 reicht nicht).
- Sprechertrennung mehrerer Personen (Diarisierung).

## Research vorab

- **Zu klärende Fragen:** Welche Modelle bietet `sherpa_onnx` (Dart-API in der genutzten Version) für Denoising/Speech Enhancement, mit Größe, Echtzeitfaktor am Handy und Lizenz? Verbessert das die Wortfehlerrate des eingesetzten ASR-Modells messbar (Whisper-artige Modelle sind teils robust, Entrauschen kann sogar schaden)? Wie wirkt es auf den Segment-Piepton? Alternativen (RNNoise, DeepFilterNet) nur falls sherpa nichts Passendes hat (dann neue Abhängigkeit begründen).
- **Testorakel ableiten:** Referenzsatz + synthetisches Rauschen, SNR vorher/nachher bzw. WER-Vergleich als Fixture unter `tests/app/`.
- **Freigabe durch den Nutzer vor der Umsetzung:** nein (Modellwahl dokumentieren; Nutzer prüft am Handy).

Vorgehen wie in `Roadmap/AGENTS.md`, Abschnitt 3, Punkt 4: aufarbeiten in `docs/research/Task_28-entrauschen.md`. **Aufarbeitung:** (offen)

## Umsetzungsschritte

1. Research inkl. Messung an einer Testaufnahme mit Rauschen (keine echten Sprachaufnahmen ins Repo).
2. Schnittstelle „Vorverarbeitung“ in der Transkriptionskette mit Fake testen (an/aus, Fehler im Denoiser → Transkription läuft ohne).
3. sherpa-Denoiser anbinden, Modell in den Katalog, Einstellung in der Oberfläche (bestehende Komponenten, `docs/design.md`).
4. Doku (`docs/architecture.md`, Testing, Checkliste) und Prüfung am Handy durch den Nutzer.

## Tests

- Dart: Kette ruft den Denoiser nur bei eingeschalteter Einstellung; Ausfall des Denoisers bricht die Transkription nicht ab; Länge/Abtastrate bleiben erhalten.
- Fixture: SNR einer verrauschten Testdatei steigt um einen im Research festgelegten Mindestwert.
- Handy (Nutzer): Notiz im Lärm, Transkript mit und ohne Entrauschen vergleichen; Rechenzeit.

## Akzeptanzkriterien

- Entrauschen läuft on-device vor dem Transkript, abschaltbar.
- Transkript in lauter Umgebung sichtbar besser (vom Nutzer am Handy bestätigt), keine merkliche Verschlechterung bei ruhiger Umgebung.
- Alle Tests grün.

## Offene Fragen / Annahmen

- Annahme: Ein zusätzlicher Modell-Download von einigen MB ist in Ordnung.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

*(wird beim Abschluss ausgefüllt)*
