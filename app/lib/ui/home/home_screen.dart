/// Startscreen „Aufnahmen“ (abgenommene Screens 1–3, docs/design.md): Geräte-Pille,
/// Speicherzeile, Sync-Fortschritt, Aufnahmen nach Tagen, Leer- und Fehlerzustand.
library;

import 'dart:io';

import 'package:flutter/material.dart';

import '../../ble/device_connection.dart';
import '../../protocol/messages.dart';
import '../../storage/recording.dart';
import '../../sync/sync_controller.dart';
import '../../transcribe/model_manager.dart';
import '../../transcribe/transcription_controller.dart';
import '../../upload/upload_controller.dart';
import '../format.dart';
import '../theme/theme.dart';
import '../widgets/banner.dart';
import '../widgets/device_pill.dart';
import '../widgets/recording_tile.dart';
import '../widgets/section_label.dart';
import '../widgets/status_chip.dart';
import '../widgets/sync_card.dart';

class HomeScreen extends StatefulWidget {
  const HomeScreen({
    super.key,
    required this.connection,
    required this.onPair,
    this.sync,
    this.transcription,
    this.upload,
    this.onCloud,
    this.onDevice,
    this.onOpen,
    this.onDownloadModel,
    this.now = DateTime.now,
  });

  final DeviceConnection connection;
  final SyncController? sync;
  final TranscriptionController? transcription;
  final UploadController? upload;

  /// Öffnet die Einrichtung der Cloud-Ablage.
  final VoidCallback? onCloud;

  /// Öffnet „Gerät & Energie“.
  final VoidCallback? onDevice;
  final VoidCallback onPair;
  final void Function(Recording)? onOpen;

  /// Startet den Download des Spracherkennungsmodells (Einstellungen).
  final VoidCallback? onDownloadModel;
  final DateTime Function() now;

  @override
  State<HomeScreen> createState() => _HomeScreenState();
}

class _Item {
  _Item({
    required this.start,
    required this.estimated,
    required this.bytes,
    required this.durationS,
    required this.chip,
    this.recording,
  });
  final DateTime start;
  final bool estimated;
  final int bytes;
  final double durationS;
  final StatusChip chip;
  final Recording? recording;
}

class _HomeScreenState extends State<HomeScreen> {
  int _seenRuns = 0;

  @override
  void initState() {
    super.initState();
    _seenRuns = widget.sync?.completedRuns ?? 0;
    widget.sync?.addListener(_onSync);
  }

  @override
  void dispose() {
    widget.sync?.removeListener(_onSync);
    super.dispose();
  }

  void _onSync() {
    final s = widget.sync!;
    if (s.completedRuns != _seenRuns) {
      _seenRuns = s.completedRuns;
      final n = s.lastResult?.pulled ?? 0;
      if (n > 0 && mounted) {
        ScaffoldMessenger.of(
          context,
        ).showSnackBar(SnackBar(content: Text(n == 1 ? '1 Aufnahme synchronisiert' : '$n Aufnahmen synchronisiert')));
      }
    }
  }

  StatusChip _chipFor(Recording r) {
    final up = widget.upload;
    if (up?.current == r.recId) return const StatusChip(ChipKind.busy, 'Wird hochgeladen …');
    if (up?.isUploaded(r.recId) ?? false) return const StatusChip(ChipKind.uploaded, 'Hochgeladen');
    final tr = widget.transcription;
    if (tr?.current == r.recId) return const StatusChip(ChipKind.busy, 'Wird transkribiert …');
    if (tr?.isTranscribed(r.recId) ?? false) return const StatusChip(ChipKind.transcribed, 'Transkribiert');
    return const StatusChip(ChipKind.synced, 'Synchronisiert');
  }

  List<_Item> _items() {
    final s = widget.sync;
    if (s == null) return [];
    final nowS = widget.now().millisecondsSinceEpoch ~/ 1000;
    final times = estimateStartTimes(s.recordings, nowS: nowS);
    final items = <_Item>[
      for (final r in s.recordings)
        _Item(
          start: DateTime.fromMillisecondsSinceEpoch(times[r.recId]!.s * 1000),
          estimated: times[r.recId]!.estimated,
          bytes: r.bytes,
          durationS: r.durationS,
          chip: _chipFor(r),
          recording: r,
        ),
    ];
    final have = {for (final r in s.recordings) r.recId};
    for (final ListEntry e in s.deviceEntries.where((e) => !have.contains(e.recId))) {
      final busy = s.progress?.recId == e.recId;
      items.add(
        _Item(
          start: e.unixS != 0 ? DateTime.fromMillisecondsSinceEpoch(e.unixS * 1000) : widget.now(),
          estimated: e.unixS == 0 || e.timeFlags != 2,
          bytes: e.bytes,
          durationS: e.frames * 0.02,
          chip: busy
              ? const StatusChip(ChipKind.busy, 'Wird geholt')
              : const StatusChip(ChipKind.device, 'Auf dem Gerät'),
        ),
      );
    }
    items.sort((a, b) => b.start.compareTo(a.start));
    return items;
  }

  @override
  Widget build(BuildContext context) {
    final listenables = <Listenable>[widget.connection, ?widget.sync, ?widget.transcription, ?widget.upload];
    return ListenableBuilder(
      listenable: Listenable.merge(listenables),
      builder: (context, _) {
        final s = widget.sync;
        final conn = widget.connection;
        final syncing = s?.state == SyncState.syncing;
        final unreachable =
            s?.state == SyncState.unreachable || (conn.state == LinkState.disconnected && conn.lastError != null);
        final items = _items();
        final showFab = s != null && !syncing && conn.state != LinkState.connected && conn.state != LinkState.none;
        return Scaffold(
          floatingActionButton: showFab
              ? FloatingActionButton.extended(
                  onPressed: s.syncNow,
                  icon: const Icon(Icons.sync_rounded),
                  label: const Text('Synchronisieren'),
                )
              : null,
          body: CustomScrollView(
            slivers: [
              SliverAppBar.large(
                title: const Text('Aufnahmen'),
                leadingWidth: 280,
                leading: Padding(
                  padding: const EdgeInsets.only(left: DictulaSpace.s4),
                  child: Align(
                    alignment: Alignment.centerLeft,
                    child: DevicePill(
                      connection: conn,
                      onTap: () => conn.state == LinkState.none ? widget.onPair() : s?.syncNow(),
                    ),
                  ),
                ),
                actions: [
                  IconButton(
                    tooltip: 'Einstellungen',
                    icon: const Icon(Icons.settings_outlined),
                    onPressed: () => _settings(context),
                  ),
                ],
              ),
              SliverPadding(
                padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, 0, DictulaSpace.s4, 96),
                sliver: SliverList.list(
                  children: [
                    if (s?.deviceStorage != null) _StorageRow(storage: s!.deviceStorage!),
                    if (unreachable && !syncing) ...[
                      const SizedBox(height: DictulaSpace.s2),
                      const ErrorBanner(
                        title: 'Gerät nicht erreichbar',
                        text:
                            'Knopf am Gerät kurz drücken, damit es 60 Sekunden lang sichtbar ist. '
                            'Dann erneut synchronisieren.',
                      ),
                    ],
                    if (s?.state == SyncState.failed && !unreachable) ...[
                      const SizedBox(height: DictulaSpace.s2),
                      const ErrorBanner(
                        title: 'Sync unterbrochen',
                        text: 'Die Verbindung ist abgerissen. Bereits geholte Teile bleiben erhalten.',
                      ),
                    ],
                    if (syncing) ...[const SizedBox(height: DictulaSpace.s2), _progress(s!)],
                    ..._sections(context, items),
                    if (items.isEmpty && !syncing) const _Empty(),
                  ],
                ),
              ),
            ],
          ),
        );
      },
    );
  }

  Widget _progress(SyncController s) {
    final p = s.progress;
    if (p == null || p.total == 0) {
      return const SyncCard(title: 'Verbinde …', value: null, subtitle: 'Liste der Aufnahmen wird geholt');
    }
    final frac = p.bytesTotal == 0 ? 1.0 : p.bytesDone / p.bytesTotal;
    var sub = '${formatSize(p.bytesDone)} von ${formatSize(p.bytesTotal)}';
    final started = s.syncStarted;
    if (started != null && p.bytesDone > 0 && frac < 1) {
      final el = DateTime.now().difference(started).inMilliseconds / 1000;
      final rest = el / p.bytesDone * (p.bytesTotal - p.bytesDone);
      if (rest.isFinite && rest > 0) sub += ' · ca. ${rest.round()} s';
    }
    return SyncCard(
      title: 'Synchronisiere ${p.index} von ${p.total}',
      trailing: '${(frac * 100).round()} %',
      value: frac,
      subtitle: sub,
    );
  }

  List<Widget> _sections(BuildContext context, List<_Item> items) {
    final out = <Widget>[];
    final now = widget.now();
    String? current;
    var group = <_Item>[];
    void flush() {
      if (group.isEmpty) return;
      out
        ..add(SectionLabel(current!))
        ..add(
          Card(
            clipBehavior: Clip.antiAlias,
            child: Column(
              children: [
                for (var i = 0; i < group.length; i++) ...[
                  if (i > 0) const Divider(indent: DictulaSpace.s4, endIndent: DictulaSpace.s4),
                  _tile(group[i]),
                ],
              ],
            ),
          ),
        );
      group = [];
    }

    for (final it in items) {
      final label = dayLabel(it.start, now);
      if (label != current) {
        flush();
        current = label;
      }
      group.add(it);
    }
    flush();
    return out;
  }

  Widget _tile(_Item it) => RecordingTile(
    title: formatClock(it.start),
    meta: formatSize(it.bytes),
    duration: formatDuration(it.durationS),
    chip: it.chip,
    estimated: it.estimated,
    onTap: it.recording != null && widget.onOpen != null ? () => widget.onOpen!(it.recording!) : null,
  );

  void _settings(BuildContext context) {
    showModalBottomSheet<void>(
      context: context,
      builder: (ctx) => SafeArea(
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            if (widget.transcription != null && widget.onDownloadModel != null)
              ListenableBuilder(
                listenable: widget.transcription!,
                builder: (context, _) {
                  final tr = widget.transcription!;
                  final p = tr.downloadProgress;
                  return ListTile(
                    leading: const Icon(Icons.record_voice_over_outlined),
                    title: const Text('Spracherkennung'),
                    subtitle: Text(
                      tr.modelReady
                          ? 'Modell geladen (Parakeet, Deutsch, offline)'
                          : p != null
                          ? 'Modell wird geladen … ${(p * 100).round()} %'
                          : tr.downloadError != null
                          ? 'Laden fehlgeschlagen (${downloadErrorText(tr.downloadError!)}) – tippen zum Fortsetzen'
                          : 'Modell laden (ca. 670 MB, WLAN empfohlen)',
                    ),
                    onTap: tr.modelReady || p != null ? null : widget.onDownloadModel,
                  );
                },
              ),
            if (widget.onDevice != null && widget.connection.state != LinkState.none)
              ListTile(
                leading: const Icon(Icons.tune_rounded),
                title: const Text('Gerät & Energie'),
                subtitle: const Text('Schlafmodus, Haltezeit, Akku, Kopplung'),
                onTap: () {
                  Navigator.pop(ctx);
                  widget.onDevice!();
                },
              ),
            if (widget.sync?.lastSyncSummary != null)
              ListTile(
                leading: const Icon(Icons.speed_rounded),
                title: const Text('Letzter Sync'),
                subtitle: Text(widget.sync!.lastSyncSummary!),
              ),
            if (widget.onCloud != null)
              ListTile(
                leading: const Icon(Icons.cloud_outlined),
                title: const Text('Cloud-Ablage'),
                subtitle: Text(
                  widget.upload?.configured ?? false
                      ? 'Eingerichtet: ${widget.upload!.config!.bucket}'
                      : 'Noch nicht eingerichtet (Cloudflare R2)',
                ),
                onTap: () {
                  Navigator.pop(ctx);
                  widget.onCloud!();
                },
              ),
            ListTile(
              leading: const Icon(Icons.bluetooth_rounded),
              title: const Text('Neu koppeln'),
              subtitle: const Text('Dreifachklick am Gerät, dann suchen'),
              onTap: () {
                Navigator.pop(ctx);
                widget.onPair();
              },
            ),
          ],
        ),
      ),
    );
  }
}

class _StorageRow extends StatelessWidget {
  const _StorageRow({required this.storage});
  final DeviceStorage storage;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final s = Theme.of(context).colorScheme;
    final style = t.bodySmall?.copyWith(color: s.onSurfaceVariant);
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: DictulaSpace.s2),
      child: Row(
        children: [
          Text('Gerät', style: style),
          const SizedBox(width: DictulaSpace.s2),
          SizedBox(width: 64, child: LinearProgressIndicator(value: storage.usedPercent / 100, minHeight: 4)),
          const SizedBox(width: DictulaSpace.s2),
          Expanded(child: Text('${storage.usedPercent} % belegt · ${storage.freeMinutes} min frei', style: style)),
        ],
      ),
    );
  }
}

class _Empty extends StatelessWidget {
  const _Empty();

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final s = Theme.of(context).colorScheme;
    return Padding(
      padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, 96, DictulaSpace.s4, DictulaSpace.s8),
      child: Column(
        children: [
          Icon(Icons.mic_none_rounded, size: 48, color: s.onSurfaceVariant),
          const SizedBox(height: DictulaSpace.s4),
          Text('Noch keine Aufnahmen', style: t.titleLarge, textAlign: TextAlign.center),
          const SizedBox(height: DictulaSpace.s2),
          Text(
            'Halte den Knopf am Gerät eine Sekunde gedrückt und sprich. Beim Loslassen wird '
            'gespeichert; die App holt die Aufnahme beim nächsten Sync.',
            style: t.bodyMedium?.copyWith(color: s.onSurfaceVariant),
            textAlign: TextAlign.center,
          ),
        ],
      ),
    );
  }
}

/// Kurzer, verständlicher Grund für einen fehlgeschlagenen Modell-Download.
String downloadErrorText(Object e) => switch (e) {
  SocketException() => 'Keine Internetverbindung',
  ModelChecksumException() => 'Datei beschädigt, wird neu geladen',
  FileSystemException() => 'Speicher voll oder nicht beschreibbar',
  HttpException(:final message) => message,
  _ => e.toString(),
};
