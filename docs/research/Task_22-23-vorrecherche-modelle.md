# Vorrecherche: wählbare Spracherkennung und lokales Sprachmodell (Titel, Ordner)

Stand 2026-12-05. Grundlage für Task_22 (Modellwahl Spracherkennung) und Task_23 (KI-Titel und Ordner-Sortierung). Beide Tasks vertiefen das im Abschnitt "Research vorab" und prüfen die als „unverifiziert“ markierten Werte, bevor Code entsteht.

**Belastbarkeit:** Aus der Cloud-Session waren huggingface.co, ai.google.dev, developers.google.com und arxiv.org gesperrt. Diese Quellen sind nur über Suchergebnisse bekannt, direkt gelesen wurde pub.dev. Werte ohne Primärquelle sind mit „(unverifiziert)“ markiert.

## 1. Spracherkennung (Deutsch), Kandidaten

| Modell | WER Deutsch | Größe | Lizenz | Laufzeit | Einschätzung |
|---|---|---|---|---|---|
| Parakeet-TDT 0.6B v3 (heute) | FLEURS 5,04 % (Modellkarte) | 670 MB int8 | CC-BY-4.0 | sherpa-onnx | bleibt Standard; schnell (Transducer) |
| Canary-180M-Flash (en/de/es/fr) | FLEURS ca. 7,2 % (unverifiziert) | ca. 150–250 MB int8 (unverifiziert) | CC-BY-4.0 | sherpa-onnx (fertiges Paket `sherpa-onnx-nemo-canary-180m-flash-en-es-de-fr-int8`) | kleine, schnelle Option |
| Whisper large-v3-turbo | ca. 4–5 % (unverifiziert) | > 1 GB int8 | MIT | sherpa-onnx | Vergleich/Alternative; deutlich langsamer, 30-s-Fenster, Halluzinationen bei Stille |
| Canary-1B-v2 | ca. 4,4 % (unverifiziert) | > 1 GB | CC-BY-4.0 | sherpa-onnx (Export unbestätigt) | nur, falls Export existiert |
| Moonshine, SenseVoice | kein brauchbares Deutsch | – | – | – | nicht anbieten |
| Voxtral Mini 3B | gut | mehrere GB | Apache-2.0 | keine sherpa-Unterstützung | nicht anbieten |
| Gemma 3n / Gemma 4 E2B/E4B (Audio) | kein belastbarer deutscher WER | 2,6–3,7 GB | Gemma 3n: Gemma Terms, Gemma 4: Apache-2.0 | LiteRT-LM | höchstens experimentell, siehe 3 |

Die ersten drei laufen über die vorhandene `sherpa_onnx`-Pipeline (anderes `OfflineModelConfig`). Dafür ist keine neue Abhängigkeit nötig, sondern nur je ein `AsrModelSpec` plus Engine-Konfiguration.

## 2. Lokales Sprachmodell für Titel und Ordner

- **Laufzeit:** `flutter_gemma` ist eingestellt (letzte Version 1.11.4). Der Nachfolger heißt `flutter_edge_ai` (2.8.0, MIT) und unterstützt LiteRT-LM (`.litertlm`), MediaPipe `.task` und GGUF als Zusatzpaket. Strukturierte JSON-Antworten liefert `ResponseFormat.jsonSchema`, das passt direkt zu `{title, folder}`. Voraussetzungen: **minSdk 30, nur arm64-v8a**, INTERNET-Berechtigung.
- **Modell-Favorit:** Gemma 4 E2B `.litertlm` (ca. 2,6 GB, Apache-2.0, mehrsprachig, laut Google ca. 50 Token/s Decode auf einem aktuellen Flaggschiff, unter 1,5 GB aktiver RAM). Verifizieren: ob das Repo gated ist und wie schnell es auf dem Handy des Nutzers läuft.
- **Leichte Alternative:** Gemma 3 1B int4 (ca. 530 MB). Nachteile: Gemma Terms, das HF-Repo ist gated und braucht einen Token des Nutzers (nie ins Repo), und Deutsch ist schwächer. Gemma 3 270M ist nur nach Fine-Tuning brauchbar.
- **Andere Wege:** Über llama.cpp (`llamadart`) lassen sich GGUF-Modelle wie Gemma oder Qwen nutzen, das läuft aber nur auf der CPU und braucht mehr Integrationsarbeit. ML Kit GenAI mit Gemini Nano ist nur für Englisch und Koreanisch validiert und an bestimmte Geräte gebunden, deshalb nicht empfohlen.
- **Prompt-Idee:** JSON-Schema mit `title` (höchstens 6 Wörter, Deutsch) und `folder` als Enum der vorhandenen Ordner plus „Unsortiert“. Das Enum zwingt das Modell auf gültige Ordner, das ist robuster als freier Text.
- **Ressourcen:** ASR- und LLM-Modell nacheinander laden und wieder freigeben, nicht gleichzeitig (RAM).

## 3. Gemma als Spracherkennung?

Gemma 3n und Gemma 4 verarbeiten Audio-Clips von höchstens 30 s. Lange Diktate müssten deshalb per VAD zerlegt werden. Einen belastbaren deutschen WER gibt es nicht, und informelle Vergleiche sehen Whisper vorn. Empfehlung: Parakeet transkribiert, Gemma verarbeitet den Text weiter. Gemma-Audio kommt höchstens als experimentelle Option infrage.

## 4. „Laden fehlgeschlagen“ beim Modell-Download

Behoben am 2026-12-05 (ohne Task): Dem Release-Manifest fehlte `android.permission.INTERNET`. Nur das Debug- und Profile-Manifest hatten sie, deshalb konnte das Release-APK weder Modelle laden noch nach R2 hochladen. Inzwischen nennen die Einstellungen auch den Grund eines Fehlers.

Weitere Ursachen, die noch auftreten können: App im Hintergrund oder Doze (Socket bricht ab, Fortsetzen per Range ist vorhanden), Netzwechsel, wenig Speicher, HTTP 401/403/429 bei gated Repos.

## Quellen

- https://pub.dev/packages/flutter_gemma, https://pub.dev/packages/flutter_edge_ai
- https://huggingface.co/nvidia/parakeet-tdt-0.6b-v3
- https://k2-fsa.github.io/sherpa/onnx/nemo/canary.html
- https://k2-fsa.github.io/sherpa/onnx/pretrained_models/whisper/index.html
- https://developers.google.com/edge/litert-lm/models/gemma-4
- https://huggingface.co/litert-community/gemma-4-e2b-it-litert-lm
- https://ai.google.dev/gemma/docs/capabilities/audio
- https://developers.googleblog.com/en/introducing-gemma-3n-developer-guide/
- https://huggingface.co/litert-community/Gemma3-1B-IT
- https://developers.google.com/ml-kit/genai/prompt/android/get-started
- https://pub.dev/packages/llamadart
