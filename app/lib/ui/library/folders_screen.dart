/// Ordnerverwaltung (Task_21): anlegen, ändern, löschen. Je Ordner eine Beschreibung (für die
/// automatische Sortierung) und optional eine Anweisung an die Claude-Routine.
library;

import 'package:flutter/material.dart';

import '../../storage/library.dart';
import '../theme/theme.dart';

class FoldersScreen extends StatelessWidget {
  const FoldersScreen({super.key, required this.library});
  final LibraryController library;

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: library,
      builder: (context, _) {
        final t = Theme.of(context).textTheme;
        final s = Theme.of(context).colorScheme;
        final folders = library.folders;
        return Scaffold(
          appBar: AppBar(
            title: const Text('Ordner'),
            actions: [
              IconButton(
                tooltip: 'Ordner anlegen',
                icon: const Icon(Icons.create_new_folder_outlined),
                onPressed: () => showFolderDialog(context, library),
              ),
            ],
          ),
          body: folders.isEmpty
              ? Padding(
                  padding: const EdgeInsets.all(DictulaSpace.s8),
                  child: Column(
                    children: [
                      Icon(Icons.folder_outlined, size: 48, color: s.onSurfaceVariant),
                      const SizedBox(height: DictulaSpace.s4),
                      Text('Noch keine Ordner', style: t.titleLarge, textAlign: TextAlign.center),
                      const SizedBox(height: DictulaSpace.s2),
                      Text(
                        'Ordner sortieren deine Aufnahmen. Mit einer Anweisung an Claude wird alles, '
                        'was in den Ordner kommt, von der Claude-Routine entsprechend verarbeitet.',
                        style: t.bodyMedium?.copyWith(color: s.onSurfaceVariant),
                        textAlign: TextAlign.center,
                      ),
                    ],
                  ),
                )
              : ListView(
                  children: [
                    for (final f in folders)
                      ListTile(
                        leading: Icon(f.instruction.isEmpty ? Icons.folder_outlined : Icons.auto_awesome_outlined),
                        title: Text(f.name),
                        subtitle: Text(
                          [
                            if (f.description.isNotEmpty) f.description,
                            if (f.instruction.isNotEmpty) 'An Claude: ${f.instruction}',
                          ].join('\n'),
                          maxLines: 3,
                          overflow: TextOverflow.ellipsis,
                        ),
                        onTap: () => showFolderDialog(context, library, existing: f),
                        trailing: IconButton(
                          tooltip: 'Ordner löschen',
                          icon: const Icon(Icons.delete_outline_rounded),
                          onPressed: () => _confirmDelete(context, f),
                        ),
                      ),
                  ],
                ),
        );
      },
    );
  }

  Future<void> _confirmDelete(BuildContext context, Folder f) async {
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: Text('Ordner „${f.name}“ löschen?'),
        content: const Text('Die Aufnahmen bleiben erhalten und gelten danach als unsortiert.'),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx, false), child: const Text('Abbrechen')),
          FilledButton(onPressed: () => Navigator.pop(ctx, true), child: const Text('Löschen')),
        ],
      ),
    );
    if (ok ?? false) await library.deleteFolder(f.name);
  }
}

/// Dialog „Ordner anlegen/ändern“; liefert den gespeicherten Namen oder null bei Abbruch.
Future<String?> showFolderDialog(BuildContext context, LibraryController library, {Folder? existing}) {
  return showDialog<String>(
    context: context,
    builder: (ctx) => _FolderDialog(library: library, existing: existing),
  );
}

class _FolderDialog extends StatefulWidget {
  const _FolderDialog({required this.library, this.existing});
  final LibraryController library;
  final Folder? existing;

  @override
  State<_FolderDialog> createState() => _FolderDialogState();
}

class _FolderDialogState extends State<_FolderDialog> {
  late final _name = TextEditingController(text: widget.existing?.name);
  late final _desc = TextEditingController(text: widget.existing?.description);
  late final _instr = TextEditingController(text: widget.existing?.instruction);
  String? _error;

  @override
  void dispose() {
    _name.dispose();
    _desc.dispose();
    _instr.dispose();
    super.dispose();
  }

  Future<void> _save() async {
    final f = Folder(name: _name.text, description: _desc.text, instruction: _instr.text);
    try {
      await widget.library.saveFolder(f, previousName: widget.existing?.name);
      if (mounted) Navigator.pop(context, f.name.trim());
    } on ArgumentError catch (e) {
      setState(() => _error = '${e.message}');
    }
  }

  @override
  Widget build(BuildContext context) {
    return AlertDialog(
      title: Text(widget.existing == null ? 'Neuer Ordner' : 'Ordner ändern'),
      content: SingleChildScrollView(
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            TextField(
              controller: _name,
              autofocus: widget.existing == null,
              decoration: InputDecoration(labelText: 'Name', errorText: _error),
            ),
            const SizedBox(height: DictulaSpace.s3),
            TextField(
              controller: _desc,
              maxLines: 2,
              decoration: const InputDecoration(labelText: 'Wofür? (hilft beim automatischen Sortieren)'),
            ),
            const SizedBox(height: DictulaSpace.s3),
            TextField(
              controller: _instr,
              maxLines: 3,
              decoration: const InputDecoration(
                labelText: 'Anweisung an Claude (optional)',
                helperText: 'z. B. „Als E-Mail an mein Team formulieren“',
              ),
            ),
          ],
        ),
      ),
      actions: [
        TextButton(onPressed: () => Navigator.pop(context), child: const Text('Abbrechen')),
        FilledButton(onPressed: _save, child: const Text('Speichern')),
      ],
    );
  }
}
