/// Screen „Gerät & Energie“ (abgenommen in Task_15, docs/design.md): Gerät, Aufnahme, Energie,
/// Wartung; Zustände verbunden, nicht verbunden, wird übertragen, Fehler, Kopplung löschen.
library;

import '../../wake/auto_sync.dart';
import '../../wake/wake_source.dart';

import 'package:flutter/material.dart';

import '../../settings/device_settings.dart';
import '../format.dart';
import '../theme/theme.dart';
import '../widgets/banner.dart';
import '../widgets/section_label.dart';

class DeviceSettingsScreen extends StatefulWidget {
  const DeviceSettingsScreen({
    super.key,
    required this.settings,
    required this.onUnpaired,
    this.firmwareUpdate,
    this.autoSync,
  });

  /// Automatisch synchronisieren, wenn das Gerät sichtbar wird (Task_24); null = ausgeblendet.
  final AutoSync? autoSync;

  final DeviceSettings settings;
  final VoidCallback onUnpaired;

  /// Inhalt der Zeile „Firmware-Update“ (Task_19); null = Platzhalter.
  final Widget? firmwareUpdate;

  @override
  State<DeviceSettingsScreen> createState() => _DeviceSettingsScreenState();
}

const _names = {
  cfgHoldMsKey: 'Haltezeit',
  cfgSleepModeKey: 'Schlafmodus',
  cfgImuThresholdKey: 'Empfindlichkeit',
  cfgImuSourceKey: 'Wecken durch',
  cfgAwakeWindowKey: 'Wachfenster',
  cfgNoteTimeoutKey: 'Notiz abschließen',
  cfgOpusKbpsKey: 'Audioqualität',
};

class _DeviceSettingsScreenState extends State<DeviceSettingsScreen> {
  DeviceSettings get s => widget.settings;
  double? _hold; // Slider während des Ziehens
  double? _window;
  double? _noteTimeout;
  int _lastNoteTimeout = 10; // Zeitfenster beim Wiedereinschalten

  @override
  void initState() {
    super.initState();
    s.load();
  }

  Future<void> _set(int key, int value) async {
    await s.set(key, value);
    if (!mounted) return;
    final m = ScaffoldMessenger.of(context)..hideCurrentSnackBar();
    if (s.error != null) {
      m.showSnackBar(
        SnackBar(
          content: const Text('Nicht übertragen'),
          action: SnackBarAction(label: 'Erneut versuchen', onPressed: s.retry),
        ),
      );
    }
  }

  Future<void> _confirmUnpair() async {
    final err = Theme.of(context).colorScheme.error;
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Kopplung löschen?'),
        content: const Text(
          'Das Handy vergisst das Gerät und das Gerät vergisst dieses Handy. Aufnahmen auf beiden Seiten '
          'bleiben erhalten. Zum erneuten Koppeln dreimal kurz drücken.',
        ),
        actions: [
          TextButton(onPressed: () => Navigator.pop(ctx, false), child: const Text('Abbrechen')),
          TextButton(
            style: TextButton.styleFrom(foregroundColor: err),
            onPressed: () => Navigator.pop(ctx, true),
            child: const Text('Löschen'),
          ),
        ],
      ),
    );
    if (ok == true) {
      await s.unpair();
      widget.onUnpaired();
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(title: const Text('Gerät & Energie')),
      body: ListenableBuilder(
        listenable: Listenable.merge([s, s.connection]),
        builder: (context, _) {
          final offline = s.offline;
          final t = Theme.of(context).textTheme;
          final c = Theme.of(context).colorScheme;
          final mode = s.values[cfgSleepModeKey] ?? 0;
          Widget dimmed(Widget w) => offline ? IgnorePointer(child: Opacity(opacity: 0.38, child: w)) : w;
          return ListView(
            padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, 0, DictulaSpace.s4, DictulaSpace.s6),
            children: [
              if (offline)
                const Padding(
                  padding: EdgeInsets.only(top: DictulaSpace.s2),
                  child: ErrorBanner(
                    title: 'Gerät nicht erreichbar',
                    text:
                        'Knopf am Gerät kurz drücken, dann sind die Einstellungen 60 Sekunden lang änderbar. '
                        'Angezeigt wird der zuletzt gelesene Stand.',
                  ),
                ),
              if (s.error != null)
                Padding(
                  padding: const EdgeInsets.only(top: DictulaSpace.s2),
                  child: ErrorBanner(
                    title: '${_names[s.error!.key]} nicht übertragen',
                    text: 'Am Gerät gilt weiter der alte Wert. Kurz drücken und erneut versuchen.',
                  ),
                ),
              const SectionLabel('GERÄT'),
              _Card(
                children: [
                  _Row(
                    leading: Container(
                      width: DictulaSpace.s2,
                      height: DictulaSpace.s2,
                      decoration: BoxDecoration(
                        shape: BoxShape.circle,
                        color: offline ? c.outline : DictulaColors.of(context).statusUploaded,
                      ),
                    ),
                    title: s.connection.deviceName ?? 'Dictula',
                    subtitle: offline
                        ? 'Nicht verbunden${s.lastSeen != null ? ' · zuletzt ${formatClock(s.lastSeen!)}' : ''}'
                        : 'Verbunden',
                  ),
                  _Row(title: 'Firmware', value: s.firmware != null ? 'Build ${s.firmware}' : '–'),
                  _Row(title: 'Hardware', value: s.hw == null ? '–' : (s.isV2 ? 'V2' : 'V1')),
                  _Meter(
                    title: 'Speicher',
                    value: s.storage == null
                        ? '–'
                        : '${s.storage!.usedPercent} % belegt · ${s.storage!.freeMinutes} min frei',
                    fraction: (s.storage?.usedPercent ?? 0) / 100,
                  ),
                  _Meter(
                    title: 'Akku',
                    value: s.batteryPct == null
                        ? 'unbekannt'
                        : s.isV2
                        ? '${s.batteryPct} %${s.charging ? ' · lädt' : ''}'
                        : 'ca. ${s.batteryPct} %',
                    fraction: (s.batteryPct ?? 0) / 100,
                    note: s.isV2
                        ? 'Gemessen an der Akkuspannung.'
                        : 'Schätzung aus der Nutzungszeit – das Gerät kann die Spannung nicht messen.',
                  ),
                ],
              ),
              const SectionLabel('AUFNAHME'),
              dimmed(
                _Card(
                  children: [
                    _Slider(
                      title: 'Haltezeit bis Aufnahme',
                      value: _hold ?? (s.values[cfgHoldMsKey] ?? 1000) / 1000,
                      min: 0.5,
                      max: 2.0,
                      divisions: 15,
                      label: (v) => '${v.toStringAsFixed(1).replaceAll('.', ',')} s',
                      ends: ('0,5 s', '2,0 s'),
                      onChanged: (v) => setState(() => _hold = v),
                      onChangeEnd: (v) {
                        setState(() => _hold = null);
                        _set(cfgHoldMsKey, (v * 1000).round());
                      },
                    ),
                    // Task_35: Opus-Bitrate (CONFIG-Schlüssel 7), ab Firmware mit Hardware-Erkennung.
                    if (s.values.containsKey(cfgOpusKbpsKey))
                      _Block(
                        children: [
                          Text('Audioqualität', style: t.bodyLarge),
                          _Segments(
                            values: [for (final k in opusKbpsChoices) (k, '$k kbps')],
                            selected: s.values[cfgOpusKbpsKey]!,
                            busy: s.saving == cfgOpusKbpsKey,
                            onSelect: (v) => _set(cfgOpusKbpsKey, v),
                          ),
                          Text(
                            'Höher klingt besser und braucht mehr Speicher. Gilt ab der nächsten Aufnahme.',
                            style: t.bodyMedium?.copyWith(color: c.onSurfaceVariant),
                          ),
                        ],
                      ),
                    // Task_26: mehrmals halten = eine Notiz; Tipp, Sync oder dieses Zeitfenster schließt sie ab.
                    // 0 = automatischer Abschluss aus, die Notiz bleibt offen bis Tipp oder Synchronisieren.
                    if (s.values.containsKey(cfgNoteTimeoutKey)) ...[
                      if ((s.firmware ?? 0) >= noteOffMinFirmware)
                        _Block(
                          children: [
                            Row(
                              children: [
                                Expanded(child: Text('Notiz automatisch abschließen', style: t.bodyLarge)),
                                Switch(
                                  key: const Key('note-auto-close'),
                                  value: s.values[cfgNoteTimeoutKey]! > 0,
                                  onChanged: s.saving == cfgNoteTimeoutKey
                                      ? null
                                      : (on) {
                                          final cur = s.values[cfgNoteTimeoutKey]!;
                                          if (cur > 0) _lastNoteTimeout = cur;
                                          _set(cfgNoteTimeoutKey, on ? _lastNoteTimeout : 0);
                                        },
                                ),
                              ],
                            ),
                            if (s.values[cfgNoteTimeoutKey] == 0)
                              Text(
                                'Aus: Die Notiz wird nur per Tipp oder „Synchronisieren“ abgeschlossen.',
                                style: t.bodySmall?.copyWith(color: Theme.of(context).colorScheme.onSurfaceVariant),
                              ),
                          ],
                        ),
                      if (s.values[cfgNoteTimeoutKey]! > 0)
                        _Slider(
                          title: 'Abschließen nach',
                          value: _noteTimeout ?? s.values[cfgNoteTimeoutKey]!.toDouble(),
                          min: 1,
                          max: 60,
                          divisions: 59,
                          label: (v) => '${v.round()} min',
                          ends: ('1 min', '60 min'),
                          onChanged: (v) => setState(() => _noteTimeout = v),
                          onChangeEnd: (v) {
                            setState(() => _noteTimeout = null);
                            _set(cfgNoteTimeoutKey, v.round());
                          },
                        ),
                    ],
                  ],
                ),
              ),
              const SectionLabel('ENERGIE'),
              dimmed(
                _Card(
                  children: [
                    _Block(
                      children: [
                        Text('Schlafmodus', style: t.bodyLarge),
                        _Segments(
                          values: s.isV2
                              ? const [(0, 'Knopf'), (1, 'Tiefschlaf')]
                              : const [(0, 'Knopf'), (1, 'Bewegung')],
                          selected: mode,
                          busy: s.saving == cfgSleepModeKey,
                          onSelect: (v) => _set(cfgSleepModeKey, v),
                        ),
                        Text(
                          standbyText(mode, v2: s.isV2),
                          style: t.bodyMedium?.copyWith(color: c.onSurfaceVariant),
                        ),
                        Row(
                          crossAxisAlignment: CrossAxisAlignment.start,
                          children: [
                            Icon(Icons.info_outline_rounded, size: 16, color: c.onSurfaceVariant),
                            const SizedBox(width: DictulaSpace.s2),
                            Expanded(
                              child: Text(
                                mode == 1 && s.isV2
                                    ? 'Im Tiefschlaf ist das Gerät für das Handy erst nach einem Knopfdruck sichtbar. '
                                          'Die Aufnahme startet nach dem Wecken etwas später.'
                                    : mode == 1
                                    ? 'Im Tiefschlaf ist das Gerät für das Handy erst nach Bewegung oder Knopfdruck '
                                          'sichtbar. Die Aufnahme startet nach dem Wecken etwa 0,4 s später.'
                                    : 'Aufnahme startet sofort. Für das Handy sichtbar nach einem Kurzklick oder '
                                          'einer Aufnahme.',
                                style: t.bodySmall?.copyWith(color: c.onSurfaceVariant),
                              ),
                            ),
                          ],
                        ),
                      ],
                    ),
                    if (mode == 1) ...[
                      // V1 weckt über die IMU; V2 hat keine (Task_35): nur das Wachfenster bleibt.
                      if (!s.isV2) ...[
                        _Block(
                          children: [
                            Text('Empfindlichkeit', style: t.bodyLarge),
                            _Segments(
                              values: const [(0, 'Hoch'), (1, 'Mittel'), (2, 'Niedrig')],
                              selected: s.values[cfgImuThresholdKey] ?? 1,
                              busy: s.saving == cfgImuThresholdKey,
                              onSelect: (v) => _set(cfgImuThresholdKey, v),
                            ),
                            Text(
                              const [
                                'Hoch: schon leichte Bewegung weckt.',
                                'Mittel: leichtes Anheben weckt, Liegen auf dem Tisch nicht.',
                                'Niedrig: nur deutliche Bewegung weckt.',
                              ][s.values[cfgImuThresholdKey] ?? 1],
                              style: t.bodyMedium?.copyWith(color: c.onSurfaceVariant),
                            ),
                          ],
                        ),
                        _Block(
                          children: [
                            Text('Wecken durch', style: t.bodyLarge),
                            _Segments(
                              values: const [(0, 'Bewegung'), (1, 'Tippen'), (2, 'Beides')],
                              selected: 0,
                              enabled: const {0},
                              onSelect: (_) {},
                            ),
                            Text(
                              'Tippen folgt mit einem späteren Firmware-Update.',
                              style: t.bodyMedium?.copyWith(color: c.onSurfaceVariant),
                            ),
                          ],
                        ),
                      ],
                      _Slider(
                        title: 'Wach bleiben nach dem Wecken',
                        value: _window ?? (s.values[cfgAwakeWindowKey] ?? 60).toDouble(),
                        min: 15,
                        max: 600,
                        divisions: 117,
                        label: (v) => v >= 120 ? '${(v / 60).round()} min' : '${v.round()} s',
                        ends: ('15 s', '10 min'),
                        onChanged: (v) => setState(() => _window = v),
                        onChangeEnd: (v) {
                          setState(() => _window = null);
                          _set(cfgAwakeWindowKey, v.round());
                        },
                      ),
                    ],
                  ],
                ),
              ),
              if (widget.autoSync != null) _AutoSyncCard(auto: widget.autoSync!, deviceId: s.connection.deviceId),
              const SectionLabel('WARTUNG'),
              _Card(
                children: [
                  // V2 misst die Akkuspannung: nichts zu setzen (Task_35)
                  if (!s.isV2)
                    _Block(
                      children: [
                        Text('Akku voll geladen?', style: t.bodyLarge),
                        Text(
                          'Nach dem Laden über Nacht setzt das die Schätzung auf 100 %.',
                          style: t.bodyMedium?.copyWith(color: c.onSurfaceVariant),
                        ),
                        Align(
                          alignment: Alignment.centerLeft,
                          child: FilledButton.tonal(
                            onPressed: offline
                                ? null
                                : () async {
                                    final pct = await s.batteryFull();
                                    if (context.mounted) {
                                      ScaffoldMessenger.of(context)
                                          .showSnackBar(SnackBar(content: Text('Akku auf $pct % gesetzt')));
                                    }
                                  },
                            child: const Text('Akku ist voll'),
                          ),
                        ),
                      ],
                    ),
                  widget.firmwareUpdate ??
                      const _Row(title: 'Firmware-Update', subtitle: 'Kommt später (über Bluetooth)'),
                  _Block(
                    children: [
                      Text(
                        'Entfernt die Kopplung auf Handy und Gerät. Danach neu koppeln mit Dreifachklick.',
                        style: t.bodyMedium?.copyWith(color: c.onSurfaceVariant),
                      ),
                      Align(
                        alignment: Alignment.centerLeft,
                        child: TextButton(
                          style: TextButton.styleFrom(foregroundColor: c.error),
                          onPressed: _confirmUnpair,
                          child: const Row(
                            mainAxisSize: MainAxisSize.min,
                            children: [
                              Icon(Icons.delete_outline_rounded),
                              SizedBox(width: DictulaSpace.s2),
                              Text('Kopplung löschen'),
                            ],
                          ),
                        ),
                      ),
                    ],
                  ),
                ],
              ),
            ],
          );
        },
      ),
    );
  }
}

class _Card extends StatelessWidget {
  const _Card({required this.children});
  final List<Widget> children;

  @override
  Widget build(BuildContext context) => Card(
    clipBehavior: Clip.antiAlias,
    child: Column(
      children: [
        for (var i = 0; i < children.length; i++) ...[if (i > 0) const Divider(), children[i]],
      ],
    ),
  );
}

class _Block extends StatelessWidget {
  const _Block({required this.children});
  final List<Widget> children;

  @override
  Widget build(BuildContext context) => Padding(
    padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, DictulaSpace.s3, DictulaSpace.s4, DictulaSpace.s4),
    child: Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        for (var i = 0; i < children.length; i++) ...[if (i > 0) const SizedBox(height: DictulaSpace.s2), children[i]],
      ],
    ),
  );
}

class _Row extends StatelessWidget {
  const _Row({required this.title, this.subtitle, this.value, this.leading});
  final String title;
  final String? subtitle;
  final String? value;
  final Widget? leading;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final c = Theme.of(context).colorScheme;
    return ConstrainedBox(
      constraints: const BoxConstraints(minHeight: 48),
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: DictulaSpace.s4, vertical: DictulaSpace.s3),
        child: Row(
          children: [
            if (leading != null) ...[leading!, const SizedBox(width: DictulaSpace.s4)],
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  Text(title, style: t.bodyLarge),
                  if (subtitle != null) Text(subtitle!, style: t.bodyMedium?.copyWith(color: c.onSurfaceVariant)),
                ],
              ),
            ),
            if (value != null) Text(value!, style: t.labelLarge?.copyWith(color: c.onSurfaceVariant)),
          ],
        ),
      ),
    );
  }
}

class _Meter extends StatelessWidget {
  const _Meter({required this.title, required this.value, required this.fraction, this.note});
  final String title;
  final String value;
  final double fraction;
  final String? note;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final c = Theme.of(context).colorScheme;
    return _Block(
      children: [
        Row(
          children: [
            Text(title, style: t.bodyLarge),
            const SizedBox(width: DictulaSpace.s2),
            Expanded(
              child: Text(
                value,
                textAlign: TextAlign.end,
                style: t.labelLarge?.copyWith(color: c.onSurfaceVariant),
              ),
            ),
          ],
        ),
        LinearProgressIndicator(value: fraction.clamp(0, 1)),
        if (note != null)
          Text(
            note!,
            style: t.bodySmall?.copyWith(color: c.onSurfaceVariant, fontStyle: FontStyle.italic),
          ),
      ],
    );
  }
}

class _Slider extends StatelessWidget {
  const _Slider({
    required this.title,
    required this.value,
    required this.min,
    required this.max,
    required this.divisions,
    required this.label,
    required this.ends,
    required this.onChanged,
    required this.onChangeEnd,
  });
  final String title;
  final double value, min, max;
  final int divisions;
  final String Function(double) label;
  final (String, String) ends;
  final ValueChanged<double> onChanged, onChangeEnd;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final c = Theme.of(context).colorScheme;
    final v = value.clamp(min, max);
    return _Block(
      children: [
        Row(
          children: [
            Expanded(child: Text(title, style: t.bodyLarge)),
            Text(label(v), style: t.labelLarge?.copyWith(color: c.onSurfaceVariant)),
          ],
        ),
        SliderTheme(
          data: SliderTheme.of(context).copyWith(
            trackHeight: 4,
            activeTrackColor: c.primary,
            inactiveTrackColor: c.primaryContainer,
            thumbColor: c.primary,
            overlayShape: SliderComponentShape.noOverlay,
            thumbShape: const RoundSliderThumbShape(enabledThumbRadius: 10),
            tickMarkShape: SliderTickMarkShape.noTickMark,
          ),
          child: Slider(
            value: v,
            min: min,
            max: max,
            divisions: divisions,
            onChanged: onChanged,
            onChangeEnd: onChangeEnd,
          ),
        ),
        Row(
          mainAxisAlignment: MainAxisAlignment.spaceBetween,
          children: [
            Text(ends.$1, style: t.bodySmall?.copyWith(color: c.onSurfaceVariant)),
            Text(ends.$2, style: t.bodySmall?.copyWith(color: c.onSurfaceVariant)),
          ],
        ),
      ],
    );
  }
}

class _Segments extends StatelessWidget {
  const _Segments({
    required this.values,
    required this.selected,
    required this.onSelect,
    this.busy = false,
    this.enabled,
  });
  final List<(int, String)> values;
  final int selected;
  final ValueChanged<int> onSelect;
  final bool busy;
  final Set<int>? enabled;

  @override
  Widget build(BuildContext context) => SegmentedButton<int>(
    showSelectedIcon: false,
    segments: [
      for (final (v, l) in values)
        ButtonSegment(
          value: v,
          enabled: enabled == null || enabled!.contains(v),
          label: Row(
            mainAxisSize: MainAxisSize.min,
            children: [
              if (busy && v == selected) ...[
                const SizedBox.square(dimension: 14, child: CircularProgressIndicator(strokeWidth: 2)),
                const SizedBox(width: DictulaSpace.s1),
              ],
              Flexible(child: Text(l, overflow: TextOverflow.ellipsis)),
            ],
          ),
        ),
    ],
    selected: {selected},
    onSelectionChanged: (s) => onSelect(s.first),
  );
}

/// Task_24: Schalter für den Sync bei geschlossener App (nur ab Android 16).
class _AutoSyncCard extends StatelessWidget {
  const _AutoSyncCard({required this.auto, required this.deviceId});
  final AutoSync auto;
  final String? deviceId;

  static String? _problem(WakeEnableResult? r) => switch (r) {
    WakeEnableResult.notFound => 'Gerät nicht gefunden. Erst einen Kurzklick am Gerät machen, dann einschalten.',
    WakeEnableResult.rejected =>
      'Nicht erlaubt. Zum Einschalten im Android-Dialog zustimmen (Kurzklick am Gerät vorher).',
    WakeEnableResult.unsupported => 'Auf diesem Handy nicht verfügbar.',
    _ => null,
  };

  @override
  Widget build(BuildContext context) {
    return ListenableBuilder(
      listenable: auto,
      builder: (context, _) {
        if (!auto.supported) return const SizedBox.shrink();
        final t = Theme.of(context).textTheme;
        final c = Theme.of(context).colorScheme;
        final problem = auto.enabled ? null : _problem(auto.lastResult);
        return _Card(
          children: [
            SwitchListTile(
              title: const Text('Automatisch synchronisieren'),
              subtitle: const Text('Wenn das Gerät sichtbar wird, auch bei geschlossener App'),
              value: auto.enabled,
              onChanged: auto.busy ? null : (v) => auto.setEnabled(v, deviceId: deviceId),
            ),
            Padding(
              padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, 0, DictulaSpace.s4, DictulaSpace.s3),
              child: Text(
                problem ??
                    'Das Handy sucht dafür dauerhaft stromsparend nach dem Gerät. Der Mehrverbrauch ist gering. '
                        'Zum Einschalten einen Kurzklick am Gerät machen und im Android-Dialog zustimmen.',
                style: t.bodySmall?.copyWith(color: problem != null ? c.error : c.onSurfaceVariant),
              ),
            ),
          ],
        );
      },
    );
  }
}
