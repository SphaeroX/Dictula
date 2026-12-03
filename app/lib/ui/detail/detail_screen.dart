/// Aufnahme-Detail (abgenommene Screens 4–5, docs/design.md): kleine App-Bar mit Teilen,
/// PlayerBar, Status, Transkript (Task_17), Hochgeladen/Erneut hochladen (Task_18), Details, Löschen mit Bestätigung.
library;

import 'package:flutter/material.dart';

import '../../player/player_controller.dart';
import '../../storage/recording.dart';
import '../format.dart';
import '../theme/theme.dart';
import '../widgets/section_label.dart';
import '../widgets/status_chip.dart';

class DetailScreen extends StatefulWidget {
  const DetailScreen({
    super.key,
    required this.recording,
    required this.path,
    required this.player,
    required this.onShare,
    required this.onDelete,
    this.estimatedStart,
    this.transcript,
    this.transcriptModel,
    this.transcribing = false,
    this.uploaded = false,
    this.onReupload,
    this.now = DateTime.now,
  });

  /// Transkript und Audio liegen in der Cloud-Ablage (Task_18).
  final bool uploaded;

  /// „Erneut hochladen“; null = Cloud-Ablage nicht eingerichtet.
  final Future<void> Function()? onReupload;

  /// Erkannter Text (Task_17) oder null.
  final String? transcript;
  final String? transcriptModel;
  final bool transcribing;

  final Recording recording;

  /// Pfad der Mediendatei auf dem Handy.
  final String path;
  final PlayerController player;
  final Future<void> Function() onShare;
  final Future<void> Function() onDelete;

  /// Geschätzter Start, wenn das Gerät keine Zeit kannte (aus der Liste).
  final DateTime? estimatedStart;
  final DateTime Function() now;

  @override
  State<DetailScreen> createState() => _DetailScreenState();
}

class _DetailScreenState extends State<DetailScreen> {
  PlayerController get p => widget.player;

  @override
  void initState() {
    super.initState();
    p.open(widget.path);
  }

  @override
  void dispose() {
    p.dispose();
    super.dispose();
  }

  Recording get r => widget.recording;

  bool get _estimated => r.unixS == null || r.time != 'synced';

  DateTime get _start {
    if (r.unixS != null) return DateTime.fromMillisecondsSinceEpoch(r.unixS! * 1000);
    return widget.estimatedStart ??
        DateTime.fromMillisecondsSinceEpoch(r.syncedAtMs).subtract(Duration(seconds: r.durationS.round()));
  }

  String get _title {
    final s = _start;
    final label = dayLabel(s, widget.now());
    final day = switch (label) {
      'HEUTE' => 'Heute',
      'GESTERN' => 'Gestern',
      _ => '${s.day.toString().padLeft(2, '0')}.${s.month.toString().padLeft(2, '0')}.${s.year}',
    };
    return '$day, ${formatClock(s)}';
  }

  static String _modelLabel(String? m) {
    if (m == null || m.isEmpty) return '–';
    if (m.startsWith('parakeet')) return 'Parakeet, Deutsch';
    if (m.contains('whisper')) return 'Whisper, Deutsch';
    return m;
  }

  Future<void> _confirmDelete() async {
    final s = Theme.of(context).colorScheme;
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Aufnahme löschen?'),
        content: Text(
          'Die Aufnahme von ${_title.replaceFirst('Heute', 'heute').replaceFirst('Gestern', 'gestern')} '
          'wird vom Handy gelöscht und ist danach nicht wiederherstellbar. Liegt sie noch auf dem Gerät, '
          'wird sie dort ebenfalls entfernt.',
        ),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx, false), child: const Text('Abbrechen')),
          TextButton(
            style: TextButton.styleFrom(foregroundColor: s.error),
            onPressed: () => Navigator.pop(ctx, true),
            child: const Text('Löschen'),
          ),
        ],
      ),
    );
    if (ok == true) await widget.onDelete();
  }

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final s = Theme.of(context).colorScheme;
    final dt = _start;
    final date =
        '${dt.day.toString().padLeft(2, '0')}.${dt.month.toString().padLeft(2, '0')}.${dt.year}, ${formatClock(dt)}';
    return Scaffold(
      appBar: AppBar(
        title: Text(_title),
        actions: [IconButton(tooltip: 'Teilen', icon: const Icon(Icons.share_outlined), onPressed: widget.onShare)],
      ),
      body: ListView(
        padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, DictulaSpace.s2, DictulaSpace.s4, DictulaSpace.s6),
        children: [
          _PlayerBar(player: p),
          const SizedBox(height: DictulaSpace.s4),
          Row(
            children: [
              if (widget.uploaded)
                const StatusChip(ChipKind.uploaded, 'Hochgeladen')
              else if (widget.transcribing)
                const StatusChip(ChipKind.busy, 'Wird transkribiert …')
              else if (widget.transcript != null)
                const StatusChip(ChipKind.transcribed, 'Transkribiert')
              else
                const StatusChip(ChipKind.synced, 'Synchronisiert'),
              if (_estimated) ...[
                const SizedBox(width: DictulaSpace.s2),
                Text('Zeit geschätzt', style: t.bodySmall?.copyWith(color: s.onSurfaceVariant)),
              ],
            ],
          ),
          const SectionLabel('TRANSKRIPT'),
          if (widget.transcript != null)
            SelectableText(widget.transcript!, style: t.bodyLarge)
          else
            Text(
              widget.transcribing ? 'Erkennung läuft …' : 'Noch nicht transkribiert',
              style: t.bodyLarge?.copyWith(color: s.onSurfaceVariant),
            ),
          const SectionLabel('DETAILS'),
          _Meta(
            rows: [
              ('Dauer', formatDuration(r.durationS)),
              ('Größe', '${formatSize(r.bytes)} · ${r.codec == 'opus' ? 'Opus' : 'ADPCM'}'),
              ('Aufgenommen', _estimated ? '$date (geschätzt)' : date),
              ('Transkription', _modelLabel(widget.transcriptModel)),
            ],
          ),
        ],
      ),
      bottomNavigationBar: SafeArea(
        child: Padding(
          padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, DictulaSpace.s2, DictulaSpace.s4, DictulaSpace.s4),
          child: Row(
            children: [
              if (widget.onReupload != null && widget.transcript != null) ...[
                FilledButton.tonal(
                  onPressed: widget.onReupload,
                  child: const Row(
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      Icon(Icons.upload_rounded),
                      SizedBox(width: DictulaSpace.s2),
                      Text('Erneut hochladen'),
                    ],
                  ),
                ),
                const SizedBox(width: DictulaSpace.s2),
              ],
              TextButton(
                style: TextButton.styleFrom(foregroundColor: s.error),
                onPressed: _confirmDelete,
                child: const Row(
                  mainAxisSize: MainAxisSize.min,
                  children: [
                    Icon(Icons.delete_outline_rounded),
                    SizedBox(width: DictulaSpace.s2),
                    Text('Löschen'),
                  ],
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }
}

class _Meta extends StatelessWidget {
  const _Meta({required this.rows});
  final List<(String, String)> rows;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final s = Theme.of(context).colorScheme;
    return Column(
      children: [
        for (final (k, v) in rows)
          Padding(
            padding: const EdgeInsets.symmetric(vertical: DictulaSpace.s1),
            child: Row(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                SizedBox(
                  width: 120,
                  child: Text(k, style: t.bodyMedium?.copyWith(color: s.onSurfaceVariant)),
                ),
                Expanded(child: Text(v, style: t.bodyMedium)),
              ],
            ),
          ),
      ],
    );
  }
}

/// PlayerBar (docs/design.md): Zeitanzeige, Slider, Zeiten, ±10 s, Play/Pause 64 dp.
class _PlayerBar extends StatelessWidget {
  const _PlayerBar({required this.player});
  final PlayerController player;

  @override
  Widget build(BuildContext context) {
    final s = Theme.of(context).colorScheme;
    final t = Theme.of(context).textTheme;
    return ListenableBuilder(
      listenable: player,
      builder: (context, _) {
        final dur = player.duration.inMilliseconds;
        final pos = player.position.inMilliseconds.clamp(0, dur == 0 ? 0 : dur);
        final playing = player.state == PlayerState.playing;
        final ready = player.state != PlayerState.loading && player.state != PlayerState.idle;
        return Card(
          child: Padding(
            padding: const EdgeInsets.all(DictulaSpace.s4),
            child: Column(
              children: [
                Text(formatDuration(pos / 1000), style: DictulaTheme.timeDisplay.copyWith(color: s.onSurface)),
                if (player.state == PlayerState.error)
                  Padding(
                    padding: const EdgeInsets.only(top: DictulaSpace.s2),
                    child: Text('Datei lässt sich nicht abspielen', style: t.bodyMedium?.copyWith(color: s.error)),
                  ),
                SliderTheme(
                  data: SliderTheme.of(context).copyWith(
                    trackHeight: 4,
                    thumbShape: const RoundSliderThumbShape(enabledThumbRadius: 10),
                    activeTrackColor: s.primary,
                    inactiveTrackColor: s.primaryContainer,
                    thumbColor: s.primary,
                    overlayShape: SliderComponentShape.noOverlay,
                  ),
                  child: Padding(
                    padding: const EdgeInsets.symmetric(vertical: DictulaSpace.s3),
                    child: Slider(
                      value: dur == 0 ? 0 : pos / dur,
                      onChanged: ready && dur > 0
                          ? (v) => player.seek(Duration(milliseconds: (v * dur).round()))
                          : null,
                    ),
                  ),
                ),
                Row(
                  mainAxisAlignment: MainAxisAlignment.spaceBetween,
                  children: [
                    Text(formatDuration(pos / 1000), style: t.bodySmall?.copyWith(color: s.onSurfaceVariant)),
                    Text(formatDuration(dur / 1000), style: t.bodySmall?.copyWith(color: s.onSurfaceVariant)),
                  ],
                ),
                const SizedBox(height: DictulaSpace.s2),
                Row(
                  mainAxisAlignment: MainAxisAlignment.center,
                  children: [
                    IconButton(
                      tooltip: '10 s zurück',
                      iconSize: 28,
                      onPressed: ready ? () => player.skip(const Duration(seconds: -10)) : null,
                      icon: const Icon(Icons.replay_10_rounded),
                    ),
                    const SizedBox(width: DictulaSpace.s6),
                    SizedBox.square(
                      dimension: 64,
                      child: IconButton.filled(
                        tooltip: playing ? 'Pause' : 'Abspielen',
                        iconSize: 32,
                        onPressed: ready ? player.toggle : null,
                        icon: Icon(playing ? Icons.pause_rounded : Icons.play_arrow_rounded),
                      ),
                    ),
                    const SizedBox(width: DictulaSpace.s6),
                    IconButton(
                      tooltip: '10 s vor',
                      iconSize: 28,
                      onPressed: ready ? () => player.skip(const Duration(seconds: 10)) : null,
                      icon: const Icon(Icons.forward_10_rounded),
                    ),
                  ],
                ),
              ],
            ),
          ),
        );
      },
    );
  }
}
