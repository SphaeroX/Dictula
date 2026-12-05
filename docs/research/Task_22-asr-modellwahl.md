# Task_22: Wählbare Spracherkennung

Stand 2026-12-05. Diese Datei baut auf `docs/research/Task_22-23-vorrecherche-modelle.md` auf.

## Gewählt

| Modell | Dateien (int8) | Größe | Lizenz | Konfiguration in sherpa-onnx |
|---|---|---|---|---|
| Parakeet-TDT 0.6B v3 (Standard) | encoder/decoder/joiner + tokens | 670 MB | CC-BY-4.0 | `nemo_transducer` |
| Canary-180M-Flash (en/de/es/fr) | encoder/decoder + tokens | 198 MB | CC-BY-4.0 | `canary`, `src_lang = tgt_lang = de` (Transkription statt Übersetzung), `use_pnc` an |

Größen und SHA-256 stammen aus der Hugging-Face-API (`/api/models/<repo>/tree/main`, LFS-OID = SHA-256). Am 2026-12-05 wurden die Dateien geladen und die Prüfsummen nachgerechnet. `tokens.txt` ist kein LFS-Objekt, deshalb wurde seine Prüfsumme lokal gerechnet.

## Nicht aufgenommen

- **Whisper large-v3-turbo:** Für sherpa-onnx gibt es keinen fertigen int8-Export im Repo `csukuangfj`. Das Modell ist autoregressiv und deutlich langsamer als Parakeet.
- **Gemma-Audio:** Clips sind auf 30 s begrenzt, und es gibt keinen belastbaren deutschen WER.
- **Pixel 11, Tensor-TPU:** sherpa-onnx kann sie nicht nutzen. Es gibt keinen ONNX-Runtime-Provider für Tensor, und NNAPI ist deprecated. Parakeet läuft deshalb weiter auf der CPU. Am PC lag der Echtzeitfaktor bei 0,3, auf dem Handy liegt er erfahrungsgemäß ebenfalls deutlich unter 1.

## Testorakel und Messung (PC, Linux x64, 4 Threads, inklusive Laden)

Referenz: `tests/vectors/asr/diktat_tts_de.wav`, Schlüsselwörter in `keywords.json`.

| Modell | Ergebnis | Echtzeitfaktor |
|---|---|---|
| Parakeet v3 | „Einkaufsliste für Samstag, Milch, Haferflocken und zwei Paprika. Außerdem den Termin beim Zahnarzt auf Dienstag verschieben.“ | 0,31 |
| Canary 180M | gleicher Text, nur ohne Komma nach „Samstag“. Die Leerzeichen, die Canary vor Satzzeichen setzt, entfernt `tidyAsrText`. | 0,19 |

Befehl: `DICTULA_ASR_DIR_<NAME>=<ordner> flutter test test/transcribe/asr_catalog_integration_test.dart` (Namen stehen im Kopf der Testdatei).
