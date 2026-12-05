/// Einstellungen „KI-Assistent“ (Task_23): Sprachmodell wählen und laden (wie Spracherkennung),
/// automatischer Titel / automatisches Sortieren, alle offenen Aufnahmen jetzt bearbeiten.
library;

import 'package:flutter/material.dart';

import '../../assistant/note_assistant.dart';
import '../../transcribe/asr_models.dart';
import '../theme/theme.dart';
import '../widgets/section_label.dart';
import 'speech_settings_screen.dart';

class AssistantSettingsScreen extends StatefulWidget {
  const AssistantSettingsScreen({super.key, required this.models, required this.settings, this.onRunNow});
  final AsrModels models;
  final AssistantSettings settings;

  /// Offene Aufnahmen sofort bearbeiten (nach Laden oder Wechsel des Modells).
  final Future<void> Function()? onRunNow;

  @override
  State<AssistantSettingsScreen> createState() => _AssistantSettingsScreenState();
}

class _AssistantSettingsScreenState extends State<AssistantSettingsScreen> {
  bool _running = false;

  Future<void> _set({bool? title, bool? sort}) async {
    final s = widget.settings;
    await s.save(autoTitle: title ?? s.autoTitle, autoSort: sort ?? s.autoSort);
    if (mounted) setState(() {});
  }

  Future<void> _run() async {
    setState(() => _running = true);
    try {
      await widget.onRunNow?.call();
    } finally {
      if (mounted) setState(() => _running = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    final s = widget.settings;
    return SpeechSettingsScreen(
      models: widget.models,
      title: 'KI-Assistent',
      section: 'SPRACHMODELL',
      hint:
          'Läuft offline auf dem Handy, nach jeder Transkription und vor dem Upload. '
          'Eigene Titel und manuell gewählte Ordner werden nie überschrieben.',
      onChanged: widget.onRunNow,
      footer: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          const SectionLabel('AUTOMATISCH'),
          Card(
            child: Column(
              children: [
                SwitchListTile(
                  title: const Text('Automatischer Titel'),
                  subtitle: const Text('Kurzer Titel statt Uhrzeit in der Liste'),
                  value: s.autoTitle,
                  onChanged: (v) => _set(title: v),
                ),
                SwitchListTile(
                  title: const Text('Automatisch sortieren'),
                  subtitle: const Text('Ordner anhand von Name und „Wofür?“ wählen'),
                  value: s.autoSort,
                  onChanged: (v) => _set(sort: v),
                ),
              ],
            ),
          ),
          const SizedBox(height: DictulaSpace.s3),
          Align(
            alignment: Alignment.centerLeft,
            child: OutlinedButton.icon(
              onPressed: _running || !s.enabled ? null : _run,
              icon: _running
                  ? const SizedBox(width: 18, height: 18, child: CircularProgressIndicator(strokeWidth: 2))
                  : const Icon(Icons.auto_awesome_outlined),
              label: const Text('Jetzt bearbeiten'),
            ),
          ),
        ],
      ),
    );
  }
}
