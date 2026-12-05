# Recherche: lokale Modelle auf dem Pixel 11 optimieren (Transkription, Titel, Ordner)

Stand 2026-12-05. Diese Recherche gehört zu keinem Task. Sie baut auf `Task_22-23-vorrecherche-modelle.md`, `Task_22-asr-modellwahl.md` und `Task_23-ki-assistent.md` auf und fragt, was auf dem Pixel 11 (Tensor G6) bei Qualität, Tempo und Akku das Beste wäre.

**Belastbarkeit:** Die Werte stammen aus Websuchen. Gelesen wurden nur Suchergebnisse, keine Primärquelle direkt. Zahlen von Einzelpersonen oder Community-Projekten sind als „(Community)“ markiert, alles andere ohne Primärquelle als „(unverifiziert)“. Vor jeder Umsetzung muss auf dem Handy gemessen werden.

## Ausgangslage (Code, Stand heute)

| Schritt | Modell | Laufzeit | Recheneinheit |
|---|---|---|---|
| Transkription | Parakeet-TDT 0.6B v3 int8 (670 MB), alternativ Canary-180M-Flash | `sherpa_onnx`, 4 Threads, Isolate | CPU |
| Titel + Ordner (ein Aufruf) | Qwen3.5 2B bzw. 0.8B GGUF Q4_K_M | `llamadart` (nur llama.cpp gebündelt), Kontext 4096, 4 Threads, `maxTokens` 96, temp 0, JSON-Schema mit Ordner-Enum | CPU |

Ergebnis am PC (Task_23): beide Qwen-Modelle sortieren 3 von 4 Testdiktaten richtig.

## Kernerkenntnis: Tensor G6 ist eine NPU-Plattform, wir nutzen nur die CPU

- Gemma 4 E2B auf dem Pixel 11, gleicher Modelltyp, verschiedene Wege:
  - TPU/NPU (AICore, Gemini Nano 4 Fast): ca. 70 Token/s Decode, 47 ms bis zum ersten Token (Community, Digital Trends / Root-Nation).
  - TPU über eine Dritt-App mit vorkompiliertem `.litertlm`: ca. 48 Token/s; Gemma 4 E4B ca. 22 Token/s (Community, note.com).
  - CPU (AI Edge Gallery): 24,7 Token/s Decode, 271 Token/s Prefill (Beebom).
- Die NPU ist also etwa doppelt bis dreimal so schnell wie die CPU und deutlich sparsamer. Für unseren Fall zählt vor allem der **Prefill** (das ganze Transkript wird eingelesen, die Ausgabe ist kurz mit höchstens 96 Token).
- **Zugang für Dritt-Apps:** Google Tensor erlaubt keine On-Device-Kompilierung (JIT) für Dritt-Apps (LiteRT-Issue #11251, das Modell fällt dann still auf die CPU zurück). Vorkompilierte Bundles je Chip funktionieren dagegen. Google listet in der LiteRT-LM-NPU-Doku ein Gemma4-E2B-Bundle für **Tensor_G6** (4 Bit, Kontext 8192), und ein Flutter-Plugin-PR meldet, dass es auf einem Pixel 11 Pro über die NPU lief (Community).
- `llamadart` kann laut pub.dev LiteRT-LM laden und auf kompatiblen Android-Geräten die NPU nutzen (`liteRtLmBackend` = NPU). Wir bündeln heute bewusst nur `llama_cpp`. **Ein NPU-Weg braucht also keine neue Abhängigkeit**, sondern nur die zusätzliche Laufzeit `litert_lm` im Build-Hook.
- **sherpa-onnx (ASR):** Es gibt keinen ONNX-Runtime-Provider für die Tensor-TPU, und NNAPI ist deprecated (siehe Task_22). Die Transkription bleibt auf der CPU.

## 1. Transkription

Sie funktioniert gut. Die Hebel sind Qualität für Deutsch und weniger verschwendete Rechenzeit, nicht ein anderes Grundmodell.

| Option | Nutzen | Aufwand/Risiko | Empfehlung |
|---|---|---|---|
| **primeline-parakeet** (deutsches Fine-Tune von Parakeet-TDT 0.6B v3, CC-BY-4.0) | Herstellerangabe: mittlere WER 2,95 % gegenüber 3,28 % für Whisper large-v3 und 3,64 % für large-v3-turbo, Tuda-De 4,11 % (unverifiziert). Gleiche Architektur und Größe, also gleiches Tempo. | sherpa-onnx-Exporte (encoder/decoder/joiner, int8) gibt es von Dritten auf HF. Selbst exportieren wäre sauberer. Nur Deutsch, mehrsprachig fällt weg. | **Ja, als dritter Katalogeintrag** (`nemo_transducer`, kein neuer Code außer `AsrModelSpec`). Am Orakel und an echten Diktaten gegen Parakeet v3 messen. |
| VAD vor der Erkennung (Silero-VAD in sherpa-onnx) | Stille und Pausen werden nicht durchgerechnet, lange Aufnahmen werden in Stücke zerlegt (weniger RAM-Spitze, Fortschritt pro Stück). Bei Diktaten mit vielen Denkpausen spürbar schneller. | Gering. Ist Teil von `sherpa_onnx`, Modell ca. 2 MB. Die Piep-Grenzen aus Task_26 beachten. | **Ja**, gut kombinierbar mit Task_28 (Entrauschen). |
| Threads | 4 Threads für die großen Kerne passen. Mehr Threads landen auf Effizienzkernen und bremsen eher. | Messen (2/4/6) mit `asr_seconds` und `realtime_factor` aus dem Frontmatter. | messen, nicht raten |
| Whisper large-v3-turbo | Bei sauberem Deutsch etwa gleichauf (4,8 % vs. 5,1 % in einem Vergleich), bei leisem oder genuscheltem Audio klar besser (33 % vs. 63 % in einem Sonderfall, Community). | > 1 GB, autoregressiv, mehrfach langsamer, Halluzinationen bei Stille. | nein, höchstens als „Qualitätsmodus“ für schwieriges Audio |
| Gemma-Audio, Gemini Nano | Clips höchstens 30 s, kein belastbarer deutscher WER. | – | nein |

## 2. Titel erzeugen

Ein Titel ist kurzes Zusammenfassen auf Deutsch. Hier zählt die Sprachqualität des LLM, und das Tempo hängt vom Prefill ab.

| Option | Qualität Deutsch | Tempo/Akku | Download | Bewertung |
|---|---|---|---|---|
| Qwen3.5 2B GGUF, CPU (heute) | ordentlich | CPU, Prefill dominiert | 1,28 GB | Ausgangspunkt |
| **Gemma 4 E2B `.litertlm` für Tensor_G6, NPU über `llamadart`/LiteRT-LM** | Laut deutschen Tests und Community besser als Qwen 3.5 bei Deutsch. Artificial Analysis Index: E2B 10 vs. Qwen3.5 2B 7. | 2–3× schneller als die CPU, deutlich weniger Akku, CPU und Thermik bleiben frei | ca. 3,45 GB (laut Task_23) | **Favorit.** Fallback: dasselbe Modell auf der CPU bzw. Qwen GGUF, wenn die NPU nicht startet. |
| Gemini Nano 4 über ML Kit Prompt API (AICore) | Basis Gemma 4, aber offiziell nur Englisch/Koreanisch validiert | am schnellsten (ca. 70 Token/s), kein Download | 0 | **Nein für die Hintergrundkette.** Kotlin-only (Platform-Channel), Kontingente, Deutsch nicht zugesichert, und ML Kit GenAI blockiert Inferenz, wenn die App nicht im Vordergrund ist (unverifiziert, mit Task_24 unvereinbar). Höchstens für „Jetzt bearbeiten“ im Vordergrund. |
| Qwen3.5 0.8B | schwächer (Ideen falsch sortiert) | schnell | 0,53 GB | nur für Geräte mit wenig Speicher |

Weitere Hebel, unabhängig vom Modell:

- **Eingabe kürzen:** Für Titel und Ordner reichen der Anfang und eine kurze Stichprobe des Diktats (z. B. die ersten ca. 1 000 Token plus der Schluss). Das senkt den Prefill bei langen Diktaten linear. Die Prompt-Präfixe (System, Ordnerliste) bleiben gleich, also lohnt sich ein KV-Cache-Präfix über mehrere Aufnahmen pro Lauf, falls `llamadart`/LiteRT-LM Session-Klonen anbietet (unverifiziert).
- **Modell pro Stapel einmal laden,** nicht pro Aufnahme (Laden kostet bei 1–3 GB mehrere Sekunden). Nach dem Stapel freigeben wie heute.
- **Kontext an Bedarf anpassen:** 4096 ist für gekürzte Eingaben genug. Das NPU-Bundle ist fest auf 8192 kompiliert.

## 3. Ordner zuordnen

Das ist eine **Klassifikation**, keine Textgenerierung. Heute macht das LLM beides in einem Aufruf, und der Ordnerfehler hängt vor allem davon ab, wie gut das „Wofür?“ beschrieben ist. Besser ist ein lernender Klassifikator:

- **Embeddings statt (bzw. vor) dem LLM:** EmbeddingGemma (308M, mehrsprachig, unter 200 MB RAM quantisiert, laut Google das beste offene mehrsprachige Embedding-Modell unter 500M auf MTEB) oder EmbeddingGemma 2 (Gemma-4-Basis, Apache-2.0, Textmodus ab 270M). Ein Diktat-Embedding dauert auf dem Handy Millisekunden.
- **Verfahren (k-NN / Prototypen):** Jeder Ordner bekommt einen Vektor aus Name, „Wofür?“ und **den Notizen, die der Nutzer von Hand dorthin sortiert oder bestätigt hat**. Eine neue Notiz geht in den Ordner mit der höchsten Kosinus-Ähnlichkeit. Liegt die Ähnlichkeit unter einer Schwelle oder ist der Abstand zum Zweitplatzierten zu klein, kommt sie nach „Unsortiert“.
- **Vorteile:** Der Assistent lernt aus jeder manuellen Korrektur, ohne Fine-Tuning. Das Ergebnis ist deterministisch, schnell und liefert eine Konfidenz. Neue Ordner funktionieren sofort über ihre Beschreibung.
- **Hybrid:** Ist die Embedding-Entscheidung unsicher, bekommt das LLM nur die zwei besten Ordner als Enum (kürzerer Prompt, leichtere Wahl).
- **Laufzeit:** llama.cpp kann GGUF-Embedding-Modelle (EmbeddingGemma) rechnen. Ob `llamadart` die Embedding-API nach Dart durchreicht, ist **unverifiziert**. Falls nicht, gibt es EmbeddingGemma auch als LiteRT-Modell (MediaPipe/LiteRT). Eine neue Abhängigkeit nur mit Begründung in `docs/architecture.md`.
- **Speicherbedarf:** Je Notiz ein Vektor (768 float32 = 3 KB) in `library.json` bzw. einer eigenen Datei, also vernachlässigbar.

## Empfehlung und Reihenfolge

1. **Messen auf dem Pixel 11** (Voraussetzung für alles): RTF der Transkription für 2/4/6 Threads, Prefill- und Decode-Token/s von Qwen3.5 2B (CPU) für ein 5-Minuten-Diktat, Akkuverbrauch pro Stapel.
2. **Ordner per Embeddings** mit Lernen aus manuellen Korrekturen. Das ist der größte Qualitätsgewinn bei geringem Rechenaufwand.
3. **Gemma 4 E2B Tensor_G6 auf der NPU** über die LiteRT-LM-Laufzeit von `llamadart` für den Titel (und den unsicheren Ordner-Fall), mit CPU-Fallback. Das ist der größte Gewinn bei Tempo und Akku, Risiko ist der Dritt-App-Zugang zur NPU.
4. **primeline-parakeet** als zusätzliches ASR-Modell im Katalog, an echten Diktaten gegen Parakeet v3 vergleichen. Dazu VAD vor der Erkennung (zusammen mit Task_28).
5. Prompt kürzen und das Modell einmal pro Stapel laden (klein, sofort machbar).

Punkte 2, 3 und 4 sind jeweils komplex im Sinne von `AGENTS.md` und brauchen einen eigenen Task in `Roadmap/Tasks/`.

## Quellen

- Tensor G6 lokal: https://www.digitaltrends.com/phones/tensor-g6-finally-proves-its-better-than-snapdragon-at-something/, https://root-nation.com/en/news-en/it-news-en/en-google-tensor-g6-outperformed-snapdragon/, https://gadgets.beebom.com/guides/google-tensor-g6-vs-tensor-g5-benchmark-specs, https://note.com/rcat999/n/n386b265e05f4?hl=en
- LiteRT-LM NPU: https://developers.google.com/edge/litert/next/litert_lm_npu, https://github.com/google-ai-edge/LiteRT/issues/11251, https://github.com/DenisovAV/flutter_edge_ai/pull/670, https://github.com/google-ai-edge/LiteRT-LM/issues/1915
- llamadart: https://pub.dev/documentation/llamadart/latest/
- Gemini Nano / ML Kit: https://developers.google.com/ml-kit/release-notes, https://developer.android.com/blog/posts/ml-kit-s-prompt-api-unlock-custom-on-device-gemini-nano-experiences, https://dev.to/prikshit/gemini-nano-or-the-cloud-eight-checks-before-you-move-a-feature-on-device-419b
- Gemma 4 vs. Qwen3.5: https://artificialanalysis.ai/models/releases/comparisons/gemma-4-e2b-vs-qwen3-5-2b, https://www.notebookcheck.com/Gemma-4-auf-Hugging-Face-Googles-Oster-UEberraschung-zum-Download.1265187.0.html, https://www.mindstudio.ai/blog/gemma-4-vs-qwen-3-5-open-weight-comparison
- ASR Deutsch: https://dev.to/yapapp/parakeet-tdt-v3-vs-whisper-large-v3-turbo-vs-apple-speech-25-language-on-device-benchmark-on-apple-3d5n, https://github.com/Mupu/SleepTalkRecorder/issues/69, https://hugface-5b9.pages.dev/primeline/parakeet-primeline, https://huggingface.co/OpenVoiceOS/primeline-parakeet-onnx, https://huggingface.co/Buttermilk03/parakeet-primeline-onnx
- Embeddings: https://developers.googleblog.com/en/introducing-embeddinggemma/, https://blog.google/innovation-and-ai/technology/developers-tools/embeddinggemma-2/
- Qwen3.5 mobil: https://huggingface.co/litert-community/Qwen3.5-2B, https://huggingface.co/qualcomm/Qwen3.5-2B
