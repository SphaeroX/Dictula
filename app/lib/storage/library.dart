/// Ordner und Titel der Aufnahmen (Task_21): eine Datei `library.json` neben den Aufnahmen.
/// Ein Ordner kann eine Beschreibung (Hilfe für die automatische Sortierung, Task_23) und eine
/// Anweisung an die Claude-Routine tragen: Aufnahmen darin werden mit dieser Anweisung hochgeladen.
library;

import 'dart:convert';
import 'dart:io';

import 'package:flutter/foundation.dart';

class Folder {
  const Folder({required this.name, this.description = '', this.instruction = ''});

  factory Folder.fromJson(Map<String, dynamic> j) => Folder(
    name: j['name'] as String,
    description: (j['description'] as String?) ?? '',
    instruction: (j['instruction'] as String?) ?? '',
  );

  final String name;

  /// Wofür der Ordner da ist (für die automatische Sortierung).
  final String description;

  /// Anweisung an die Claude-Routine; leer = normale Verarbeitung.
  final String instruction;

  Map<String, dynamic> toJson() => {'name': name, 'description': description, 'instruction': instruction};
}

class NoteMeta {
  NoteMeta({this.folder, this.title, this.titleManual = false, this.folderManual = false, this.suggested = false});

  factory NoteMeta.fromJson(Map<String, dynamic> j) => NoteMeta(
    folder: j['folder'] as String?,
    title: j['title'] as String?,
    titleManual: j['title_manual'] == true,
    folderManual: j['folder_manual'] == true,
    suggested: j['suggested'] == true,
  );

  String? folder;
  String? title;
  bool titleManual;
  bool folderManual;

  /// Der Assistent hat diese Aufnahme schon bearbeitet (nicht erneut vorschlagen).
  bool suggested;

  bool get isEmpty => folder == null && title == null && !suggested;

  Map<String, dynamic> toJson() => {
    'folder': ?folder,
    'title': ?title,
    if (titleManual) 'title_manual': true,
    if (folderManual) 'folder_manual': true,
    if (suggested) 'suggested': true,
  };
}

class LibraryStore {
  LibraryStore(this.file);
  final File file;

  Future<(List<Folder>, Map<int, NoteMeta>)> load() async {
    if (!file.existsSync()) return (<Folder>[], <int, NoteMeta>{});
    try {
      final j = jsonDecode(await file.readAsString()) as Map<String, dynamic>;
      final folders = [for (final f in (j['folders'] as List? ?? [])) Folder.fromJson(f as Map<String, dynamic>)];
      final notes = <int, NoteMeta>{
        for (final e in (j['notes'] as Map<String, dynamic>? ?? {}).entries)
          int.parse(e.key): NoteMeta.fromJson(e.value as Map<String, dynamic>),
      };
      return (folders, notes);
    } catch (_) {
      return (<Folder>[], <int, NoteMeta>{});
    }
  }

  Future<void> save(List<Folder> folders, Map<int, NoteMeta> notes) async {
    file.parent.createSync(recursive: true);
    final text = const JsonEncoder.withIndent(' ').convert({
      'folders': [for (final f in folders) f.toJson()],
      'notes': {
        for (final e in notes.entries)
          if (!e.value.isEmpty) '${e.key}': e.value.toJson(),
      },
    });
    final tmp = File('${file.path}.tmp');
    await tmp.writeAsString(text, flush: true);
    await tmp.rename(file.path);
  }
}

class LibraryController extends ChangeNotifier {
  LibraryController(this.store);
  final LibraryStore store;

  List<Folder> _folders = [];
  Map<int, NoteMeta> _notes = {};
  bool _disposed = false;

  List<Folder> get folders => List.unmodifiable(_folders);
  Folder? folder(String name) => _folders.where((f) => f.name == name).firstOrNull;
  String? folderOf(int recId) => _notes[recId]?.folder;
  String? titleOf(int recId) => _notes[recId]?.title;
  bool wasSuggested(int recId) => _notes[recId]?.suggested ?? false;

  /// Aufnahmen aus [recIds] im Ordner [name] (null = unsortiert), Reihenfolge bleibt.
  List<int> inFolder(Iterable<int> recIds, String? name) => [
    for (final id in recIds)
      if (folderOf(id) == name) id,
  ];

  Future<void> init() async {
    final (folders, notes) = await store.load();
    _folders = folders;
    _notes = notes;
    // Zuordnungen zu Ordnern, die es nicht mehr gibt, gelten als unsortiert
    for (final n in _notes.values) {
      if (n.folder != null && folder(n.folder!) == null) n.folder = null;
    }
    _notify();
  }

  NoteMeta _meta(int recId) => _notes.putIfAbsent(recId, NoteMeta.new);

  /// Legt einen Ordner an oder ändert ihn ([previousName] = bisheriger Name beim Umbenennen).
  Future<void> saveFolder(Folder f, {String? previousName}) async {
    final name = f.name.trim();
    if (name.isEmpty) throw ArgumentError('Name fehlt');
    final clash = _folders.any((o) => o.name.toLowerCase() == name.toLowerCase() && o.name != previousName);
    if (clash) throw ArgumentError('Ordner „$name“ gibt es schon');
    final clean = Folder(name: name, description: f.description.trim(), instruction: f.instruction.trim());
    final i = previousName == null ? -1 : _folders.indexWhere((o) => o.name == previousName);
    if (i < 0) {
      _folders.add(clean);
    } else {
      _folders[i] = clean;
      for (final n in _notes.values) {
        if (n.folder == previousName) n.folder = name;
      }
    }
    await _save();
  }

  Future<void> deleteFolder(String name) async {
    _folders.removeWhere((f) => f.name == name);
    for (final n in _notes.values) {
      if (n.folder == name) n.folder = null;
    }
    await _save();
  }

  /// Manuelles Verschieben (null = unsortiert); der Assistent ändert diese Wahl danach nicht mehr.
  Future<void> move(Iterable<int> recIds, String? name) async {
    if (name != null && folder(name) == null) throw ArgumentError('Ordner „$name“ gibt es nicht');
    for (final id in recIds) {
      _meta(id)
        ..folder = name
        ..folderManual = true;
    }
    await _save();
  }

  Future<void> setTitle(int recId, String? title) async {
    final t = title?.trim();
    _meta(recId)
      ..title = (t == null || t.isEmpty) ? null : t
      ..titleManual = t != null && t.isNotEmpty;
    await _save();
  }

  /// Vorschlag des Assistenten: überschreibt keine manuelle Wahl, unbekannte Ordner werden ignoriert.
  Future<void> applySuggestion(int recId, {String? title, String? folder}) async {
    final m = _meta(recId)..suggested = true;
    final t = title?.trim();
    if (!m.titleManual && t != null && t.isNotEmpty) m.title = t;
    if (!m.folderManual && folder != null && this.folder(folder) != null) m.folder = folder;
    await _save();
  }

  /// Gelöschte Aufnahmen vergessen.
  Future<void> forget(Iterable<int> recIds) async {
    recIds.forEach(_notes.remove);
    await _save();
  }

  /// Zusätzliche Frontmatter-Felder für den Upload (Titel, Ordner, Anweisung an die Routine).
  Map<String, String> frontmatterOf(int recId) {
    final n = _notes[recId];
    if (n == null) return {};
    final f = n.folder == null ? null : folder(n.folder!);
    return {
      'title': ?n.title,
      'folder': ?f?.name,
      if (f != null && f.instruction.isNotEmpty) 'ai_instruction': f.instruction,
    };
  }

  Future<void> _save() async {
    await store.save(_folders, _notes);
    _notify();
  }

  void _notify() {
    if (!_disposed) notifyListeners();
  }

  @override
  void dispose() {
    _disposed = true;
    super.dispose();
  }
}
