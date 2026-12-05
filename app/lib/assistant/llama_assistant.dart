/// TextAssistant mit llama.cpp über `llamadart` (MIT, fertige Binaries, Task_23). Lädt das GGUF-Modell
/// beim ersten Vorschlag, erzwingt die Antwort per JSON-Schema (GBNF) und gibt das Modell nach
/// jedem Lauf wieder frei (RAM).
library;

import 'package:llamadart/llamadart.dart';

import '../storage/library.dart';
import '../transcribe/model_manager.dart';
import 'note_assistant.dart';

/// Wählbare Sprachmodelle; das erste ist der Standard. Größen und SHA-256 stammen aus der
/// Hugging-Face-API und wurden am 2026-12-05 nachgerechnet. Lizenz Apache-2.0, nicht gated.
const qwen35_2b = AsrModelSpec(
  name: 'qwen3.5-2b-q4_k_m',
  label: 'Qwen3.5 2B (Standard)',
  summary: 'Gute Titel und Sortierung auf Deutsch',
  files: [
    ModelFile(
      'model.gguf',
      'https://huggingface.co/unsloth/Qwen3.5-2B-GGUF/resolve/main/Qwen3.5-2B-Q4_K_M.gguf',
      1280835840,
      'aaf42c8b7c3cab2bf3d69c355048d4a0ee9973d48f16c731c0520ee914699223',
    ),
  ],
);

const qwen35_08b = AsrModelSpec(
  name: 'qwen3.5-0.8b-q4_k_m',
  label: 'Qwen3.5 0.8B (klein)',
  summary: 'Schneller und kleiner, Titel einfacher',
  files: [
    ModelFile(
      'model.gguf',
      'https://huggingface.co/unsloth/Qwen3.5-0.8B-GGUF/resolve/main/Qwen3.5-0.8B-Q4_K_M.gguf',
      532517120,
      'bd258782e35f7f458f8aced1adc053e6e92e89bc735ba3be89d38a06121dc517',
    ),
  ],
);

const llmCatalog = [qwen35_2b, qwen35_08b];

/// Höchstens so viele Zeichen des Transkripts gehen ans Modell (Kontext 4096 Token).
const maxTranscriptChars = 6000;

class LlamaAssistant implements TextAssistant {
  LlamaAssistant(this.modelPath, {this.threads = 4});

  /// Pfad der GGUF-Datei des aktiven Modells.
  final String Function() modelPath;
  final int threads;

  LlamaEngine? _engine;
  String? _loadedPath;

  Future<LlamaEngine> _load() async {
    final path = modelPath();
    if (_engine != null && _loadedPath == path) return _engine!;
    await release();
    _engine = await LlamaEngine.load(
      LlamaModel(ModelSource.path(path)),
      params: ModelParams(contextSize: 4096, numberOfThreads: threads),
    );
    _loadedPath = path;
    return _engine!;
  }

  @override
  Future<Suggestion> suggest(String transcript, List<Folder> folders) async {
    final e = await _load();
    final text = transcript.length > maxTranscriptChars ? transcript.substring(0, maxTranscriptChars) : transcript;
    final json = await e.createStructuredJson(
      [LlamaChatMessage.fromText(role: LlamaChatRole.user, text: suggestionPrompt(text, folders))],
      output: LlamaStructuredOutput.jsonSchema(schema: suggestionSchema(folders), decoder: (j) => j),
      params: const GenerationParams(maxTokens: 96, temp: 0),
      enableThinking: false,
    );
    return parseSuggestion(json, folders);
  }

  @override
  Future<void> release() async {
    final e = _engine;
    _engine = null;
    _loadedPath = null;
    await e?.dispose();
  }
}
