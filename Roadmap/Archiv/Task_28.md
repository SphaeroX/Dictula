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

Vorgehen wie in `Roadmap/AGENTS.md`, Abschnitt 3, Punkt 4: aufarbeiten in `docs/research/Task_28-entrauschen.md`. **Aufarbeitung:** [docs/research/Task_28-entrauschen.md](../../docs/research/Task_28-entrauschen.md)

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

- 2026-12-16: Research durch einen Fable-Subagenten (Messung auf dem Host mit `diktat_tts_de.wav` und synthetischem Rauschen, Parakeet v3 und Canary). Ergebnis: volle Entrauschung (GTCRN, DPDFNet) verschlechtert die WER deutlich (Parakeet 15,8 → 29,0 % mit GTCRN), gedämpft auf 12 dB leicht besser (14,1 %). Gewählt: DPDFNet baseline, 12 dB, nur bei geschätztem SNR < 10 dB, Standard aus. Keine neue Abhängigkeit (sherpa_onnx 2.0.3 hat `OfflineSpeechDenoiser`).
- Umsetzung (TDD): `denoise.dart` (Schnittstelle, SNR-Schätzung, Schwelle, 60-s-Blöcke mit 2 s Vorlauf, Länge immer wie das Original, Ausfall → Original), `sherpa_denoiser.dart`, `denoise_settings.dart`, `dpdfnetBaseline` im `model_manager.dart` (nicht in `asrCatalog`), `DenoiseTile` im Screen „Spracherkennung“, Anbindung über `DeviceSpeechEngine(denoiseModel:)` → `transcribeWithSpec` (im Isolate, vor `splitForAsr`).
- Integrationstest mit echtem Modell auf dem Host: SI-SDR −0,0 → 8,3 dB (Orakel ≥ 5 dB), Länge gleich.
- Piepton (Task_26): wird vom Modell stark gedämpft und taucht weder mit noch ohne Entrauschen im Transkript auf; keine Sonderbehandlung.
- Abspielen der bereinigten Fassung nicht umgesetzt (laut Research nicht billig und für Erkennung, nicht zum Hören abgestimmt).
- Nebenbefund behoben (TDD, `model_urls_pinned_test.dart`): Hugging Face hat den Parakeet-Encoder auf `main` am 2026-12-14 ersetzt; neue Downloads wären an der Prüfsumme gescheitert. URLs auf Commit `ed5d7456…` (Parakeet) bzw. `9077164e…` (Canary) gepinnt; Größe und Hash aller Dateien gegen diese Commits geprüft.
- Prüfung: flutter test 322 grün (16 übersprungen, davon der neue Integrationstest ohne Modell), analyze/format sauber.
- Offen: Vergleich im Lärm am Pixel durch den Nutzer (`docs/test-checklist.md` 2.14–2.15). Die Schwelle 10 dB stammt aus synthetischen Daten und ist am Handy zu bestätigen.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [x] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Bestätigung im Lärm am Pixel durch den Nutzer offen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Entrauschen mit DPDFNet über sherpa-onnx, Standard aus, nur bei lautem Hintergrund und gedämpft. Keine Wiedergabe der bereinigten Fassung.
- **Learnings & Stolpersteine:** Mehr Entrauschung ist nicht besser: moderne ASR-Modelle sind robust gegen Rauschen, die Artefakte des Entrauschers schaden mehr. DPDFNet liefert bei sehr kurzen Eingaben 640 Samples, GTCRN kürzt auf Vielfache von 256 – Länge immer selbst angleichen. `debug` ist im sherpa-Config standardmäßig an.
- **Wichtige Entscheidungen und ihre Gründe:** Schwelle statt immer an, damit ruhige Aufnahmen unverändert bleiben. DPDFNet baseline statt DPDFNet2/4, weil gleich gut und schneller. Modell nur aus dem sherpa-Release (Hugging-Face-Dateien haben andere Hashes).
- **Auswirkungen auf Folge-Tasks:** Stimmengewirr löst das Modell nicht; VoxLock (Stimmabdruck, 79 MB) wäre ein eigener Task, falls der Nutzer das braucht.
- **Hinweise zu Tests und Befehlen:** Integrationstest `DICTULA_DENOISE_MODEL=<pfad> flutter test test/transcribe/denoise_integration_test.dart`. Skripte und Messdaten des Research lagen nur im Scratchpad, nicht im Repo.
