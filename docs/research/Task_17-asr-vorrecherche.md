# Vorrecherche Task_17: Deutsche Spracherkennung auf dem Android-Handy

> Wann lesen: bevor du Spracherkennung, Modell-Download oder Audio-Vorbereitung in `app/lib/transcribe/` änderst. **Status: freigegeben und umgesetzt (Task_17, 2026-12-03).** Freigabe: Der Vorschlag unten stand in der Zusammenfassung, auf die der Nutzer mit „Sieht alles gut aus mach weiter“ antwortete; der Vergleich mit eigenen Diktaten am Zielhandy (Punkt 4 unten) steht noch aus.

## Kandidaten (deutsche Fehlerrate, Größe, Tempo)

| Modell (Engine) | Download | Deutsche WER | geschätzter Echtzeitfaktor Flaggschiff 2024/25 |
|---|---|---|---|
| Whisper small int8/q8 | 190–264 MB | FLEURS 10,2 % | ~0,15 |
| Whisper large-v3-turbo int8 (sherpa-onnx) | ~1,04 GB | CV19 3,85 % | ~0,2–0,3 (geschätzt) |
| primeline/whisper-large-v3-turbo-german (Apache-2.0) | ~0,6–1 GB | CV19 3,20 %, Tuda 6,44 % | wie turbo; ONNX-Export ungetestet |
| NVIDIA Parakeet-TDT-0.6b-v3 int8 (sherpa-onnx, CC-BY-4.0) | ~640 MB | FLEURS 5,04 %, mit Satzzeichen | ~0,03–0,05 |
| Canary-180m-flash (sherpa-onnx) | ~273 MB | MLS 4,81 % | schnell (ungeprüft) |

Quellen: Whisper-Paper (arXiv 2212.04356), Modellkarten auf Hugging Face (primeline, nvidia), sherpa-onnx-Doku, Benchmark auf Galaxy S10 (voiceping.net, sherpa-onnx: turbo RTF 0,60, Parakeet v3 RTF 0,09, whisper.cpp deutlich langsamer). Die WER-Zahlen stammen aus verschiedenen Testsätzen und sind nur grob vergleichbar.

## Einbindung in Flutter

- **Empfehlung: `sherpa_onnx`** (offizielles k2-fsa-Paket, Apache-2.0, FFI, aktiv gepflegt; Whisper, Parakeet, Canary, Silero-VAD hinter einer Schnittstelle). Whisper verarbeitet höchstens 30 s je Aufruf → lange Aufnahmen per VAD in Segmente teilen.
- `whisper_ggml` (MIT) zieht einen FFmpeg-Fork nach sich; `whisper_flutter_new` ist GPL-3.0 und veraltet → nicht verwenden.
- Modelle nicht ins APK, sondern beim ersten Start über WLAN laden (Prüfsumme, Fortsetzen), Modellwahl in der App.

## Opus → PCM

- Android dekodiert Opus in Ogg über `MediaExtractor`/`MediaCodec` (Ausgabe 48 kHz, danach 3:1 auf 16 kHz).
- Alternative, besser testbar: Ogg-Seiten in reinem Dart zerlegen (das Format erzeugt die App selbst) und libopus per FFI (`opus_dart`/`opus_flutter`, BSD; Pakete älter).
- `ffmpeg_kit` ist eingestellt → nicht verwenden.

## Akku und Wärme

Keine veröffentlichten Messungen. Schätzung: 30 min Aufnahme mit turbo ≈ 7,5 min Rechenzeit ≈ 3–4 % Akku; mit Parakeet < 1 %. Empfehlung: kurze Aufnahmen sofort, lange über WorkManager (`BatteryNotLow`, optional `RequiresCharging`), 4 Threads, segmentweise fortsetzbar.

## Vorschlag zur Freigabe

1. Engine `sherpa_onnx`.
2. Standardmodell **Parakeet-TDT-0.6b-v3** (640 MB, sehr schnell, gute deutsche Werte, Satzzeichen).
3. Optional „genauer“: **Whisper large-v3-turbo (deutsch feinjustiert)** mit ~1 GB, langsamer.
4. Vor der endgültigen Wahl mit 5–10 eigenen Diktaten auf dem Zielhandy vergleichen.
5. Neue Abhängigkeiten mit Begründung: `sherpa_onnx`, `workmanager`, ggf. `opus_flutter`.

## Umsetzung (Task_17)

- **Engine/Modell:** `sherpa_onnx` 2.0.3, Parakeet-TDT-0.6b-v3 int8 (`modelType: nemo_transducer`). Download beim ersten Bedarf aus Hugging Face `csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8` (4 Dateien, 670,6 MB, SHA-256 fest im Code, Fortsetzen per HTTP-Range). Release-APK arm64: 45,5 MB.
- **Opus → PCM:** Die App liest ihre eigenen Ogg-Dateien in Dart (`readOggOpus`) und dekodiert die Pakete mit Androids MediaCodec (`audio/opus`, ab Android 5; OpusHead als csd-0, Pre-Skip als csd-1 in ns, Seek-Preroll 80 ms als csd-2) → PCM16 48 kHz → FIR-Tiefpass (95 Taps, Hann, Grenze 7 kHz) und Dezimierung 3:1 → 16 kHz. So entfällt der Ogg-Container-Support von MediaExtractor (erst ab Android 10).
- **Lange Aufnahmen:** Segmente ≤ 30 s, Schnitt an der leisesten 20-ms-Stelle der letzten 5 s vor der Grenze; Texte werden mit Leerzeichen verbunden.

## Testorakel

| Prüfung | Orakel | Test |
|---|---|---|
| Ogg lesen | Rundreise mit dem byte-genau geprüften Schreiber (`buildOggOpus`, CLI-Vektor) | `audio_prep_test.dart` |
| Resampler Durchlass | Sinus 1 kHz, Pegel ±0,2 dB, Länge n/3 | `audio_prep_test.dart` |
| Resampler Sperrbereich | Sinus 12 kHz (über 8 kHz Nyquist) ≥ 40 dB gedämpft | `audio_prep_test.dart` |
| Segmentierung | Summe der Längen = Eingang, alle ≤ 30 s, Schnitt in eingebauter Pause 27,0–27,4 s | `audio_prep_test.dart` |
| Erkennung | synthetisches Diktat `tests/vectors/asr/diktat_tts_de.wav` (Windows-Stimme „Hedda“), ≥ 7 von 8 Schlüsselwörtern | `sherpa_integration_test.dart` (opt-in) |

## Messung

- PC (Windows x64, 4 Threads, inkl. Modell laden): Transkript wortgleich zum Vorlagetext, Echtzeitfaktor 0,24 (2026-12-03).
- Zielhandy: offen (kein Handy am Entwicklungs-PC).

Pflege: Bei Modellwechsel Spezifikation (`parakeetV3` in `model_manager.dart`), Integrationstest und diese Datei gemeinsam ändern.
