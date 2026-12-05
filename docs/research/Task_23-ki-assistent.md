# Task_23: KI-Assistent für Titel und Ordner-Sortierung

Stand 2026-12-05. Diese Datei baut auf `docs/research/Task_22-23-vorrecherche-modelle.md` auf und ergänzt die zweite Recherche, die nicht auf Gemma beschränkt war.

## Laufzeit: `llamadart` 0.25.1 (MIT)

- **Warum:** Das Paket wird aktiv gepflegt (verifizierter Publisher, Release im Dezember 2026). Die Binaries kommen fertig über den Build-Hook, ein NDK-Build ist nicht nötig. Es kann GGUF über llama.cpp und `.litertlm` über LiteRT-LM laden. Strukturierte JSON-Ausgabe läuft per Schema, das intern als GBNF erzwungen wird.
- **Verworfen:**
  - `flutter_edge_ai`, der Nachfolger von flutter_gemma: braucht minSdk 30 und viele Begleitpakete.
  - `llama_cpp_dart`: liefert keine Binaries mit.
  - `fllama`: wird nicht mehr gepflegt.
  - `cactus`: braucht für die NPU einen Pro-Key und hat einen Cloud-Fallback.
  - ML Kit GenAI (Gemini Nano): offiziell nur für Englisch und Koreanisch validiert.
- **Bündelung:** Über `hooks.user_defines.llamadart.llamadart_native_runtimes: [llama_cpp]` kommt nur llama.cpp ins APK. LiteRT-LM ist für ein späteres NPU-Modell vorgesehen.

## Modelle (GGUF Q4_K_M, Apache-2.0, nicht gated)

| Modell | Größe | SHA-256 (HF-LFS, nachgerechnet) |
|---|---|---|
| Qwen3.5 2B (Standard) | 1 280 835 840 B | `aaf42c8b…699223` |
| Qwen3.5 0.8B (klein) | 532 517 120 B | `bd258782…dc517` |

Verworfen bzw. später:

- **Gemma 4 E2B als `.litertlm`:** Apache-2.0, ein eigenes Bundle für Tensor G6 (Pixel 11, NPU, 3,45 GB) existiert. Das NPU-Packaging ließ sich ohne Handy nicht prüfen, deshalb ist es als Folgearbeit vorgesehen.
- **Llama 3.2 und Gemma 3 1B:** Beide Repos sind gated und brauchen einen Token.
- **LFM2.5:** Die Lizenz enthält eine Umsatzgrenze.

## Verfahren

- **Prompt (Deutsch):** Er nennt die Ordner mit „Wofür?“ und als Ausweg „Unsortiert“. Das Diktat steht im Block `<diktat>` und wird als Inhalt behandelt, nicht als Anweisung.
- **Schema:** `title` ist ein String, `folder` ist ein Enum aus den Ordnernamen plus „Unsortiert“. Temperatur 0, höchstens 96 Token, Thinking aus.
- **Nachprüfung:** `parseSuggestion` kürzt den Titel auf 6 Wörter bzw. 60 Zeichen. Ein unbekannter Ordner wird zu null.
- **Ablauf:** Nach der Transkription, wenn die Warteschlange leer ist, dann der Upload. Der Upload hält Aufnahmen zurück, die der Assistent noch nicht bearbeitet hat (`holdBack`). Nach 2 Fehlversuchen gilt eine Aufnahme als bearbeitet, damit der Upload nicht dauerhaft blockiert.
- **Speicher:** Das Modell wird nach jedem Lauf freigegeben. Spracherkennung und Sprachmodell laufen nacheinander.

## Testorakel und Messung (PC, Linux x64, CPU, 4 Threads)

Orakel: `tests/vectors/assistant/sorting.json` mit 4 erfundenen Diktaten. Mindestens 3 müssen im erwarteten Ordner landen.

| Modell | Einkauf | Arbeit | Ideen | Gesundheit | Zeit für 4 inkl. Laden |
|---|---|---|---|---|---|
| Qwen3.5 0.8B | ✓ „Einkaufsliste“ | ✓ „Meeting mit Anna“ | ✗ Einkauf | ✓ „Zahnarzt Termin“ | 6,7 s |
| Qwen3.5 2B | ✓ „Samstag Einkauf“ | ✓ „Meeting Budget Phoenix“ | ✓ „App-Ideen“ | ✗ Arbeit („Termin verschieben“) | 12,7 s |

Befund: Beide treffen 3 von 4. Je genauer das „Wofür?“ eines Ordners beschrieben ist, desto besser die Wahl. Falsch sortierte Notizen verschiebt man von Hand, der Assistent überschreibt das danach nicht mehr. Befehl: `DICTULA_LLM_MODEL=<datei.gguf> flutter test test/assistant/llama_integration_test.dart`.
