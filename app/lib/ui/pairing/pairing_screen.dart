/// Einrichtung / Pairing (abgenommene Screens 6–9, docs/design.md).
library;

import 'package:flutter/material.dart';

import '../../ble/central.dart';
import '../../ble/device_connection.dart';
import '../../ble/pairing_flow.dart';
import '../theme/theme.dart';
import '../widgets/banner.dart';
import '../widgets/section_label.dart';

class PairingScreen extends StatefulWidget {
  const PairingScreen({super.key, required this.central, required this.connection, required this.onDone});

  final DictulaCentral central;
  final DeviceConnection connection;
  final VoidCallback onDone;

  @override
  State<PairingScreen> createState() => _PairingScreenState();
}

class _PairingScreenState extends State<PairingScreen> {
  late final PairingFlow flow = PairingFlow(widget.central, widget.connection);

  @override
  void dispose() {
    flow.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      body: SafeArea(
        child: ListenableBuilder(
          listenable: flow,
          builder: (context, _) => Padding(
            padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, DictulaSpace.s6, DictulaSpace.s4, DictulaSpace.s4),
            child: switch (flow.step) {
              PairingStep.gesture => _Gesture(flow: flow, onLater: widget.onDone),
              PairingStep.searching || PairingStep.found || PairingStep.pairing => _Found(flow: flow),
              PairingStep.done => _Done(flow: flow, onDone: widget.onDone),
              PairingStep.failed => _Failed(flow: flow),
            },
          ),
        ),
      ),
    );
  }
}

class _StepDots extends StatelessWidget {
  const _StepDots(this.active);
  final int active;

  @override
  Widget build(BuildContext context) {
    final s = Theme.of(context).colorScheme;
    return Row(
      children: [
        for (var i = 0; i < 3; i++)
          Container(
            margin: const EdgeInsets.only(right: DictulaSpace.s2),
            width: i == active ? DictulaSpace.s6 : DictulaSpace.s2,
            height: DictulaSpace.s2,
            decoration: BoxDecoration(
              color: i == active ? s.primary : s.outlineVariant,
              borderRadius: BorderRadius.circular(DictulaRadius.full),
            ),
          ),
      ],
    );
  }
}

class _Head extends StatelessWidget {
  const _Head({required this.step, required this.title, required this.text, this.center = false});
  final int step;
  final String title;
  final String text;
  final bool center;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final s = Theme.of(context).colorScheme;
    final align = center ? CrossAxisAlignment.center : CrossAxisAlignment.start;
    final ta = center ? TextAlign.center : TextAlign.start;
    return Column(
      crossAxisAlignment: align,
      children: [
        if (!center) ...[_StepDots(step), const SizedBox(height: DictulaSpace.s6)],
        Text(title, style: t.headlineSmall, textAlign: ta),
        const SizedBox(height: DictulaSpace.s2),
        Text(
          text,
          style: t.bodyLarge?.copyWith(color: s.onSurfaceVariant),
          textAlign: ta,
        ),
      ],
    );
  }
}

/// Bottom-Bereich: Hauptaktion als Filled-Button, Nebenaktion als Text-Button.
class _Bottom extends StatelessWidget {
  const _Bottom({required this.children});
  final List<Widget> children;

  @override
  Widget build(BuildContext context) => Column(
    crossAxisAlignment: CrossAxisAlignment.stretch,
    children: [
      for (final c in children)
        Padding(
          padding: const EdgeInsets.only(top: DictulaSpace.s2),
          child: c,
        ),
    ],
  );
}

class _DeviceIllustration extends StatelessWidget {
  const _DeviceIllustration();

  @override
  Widget build(BuildContext context) {
    final s = Theme.of(context).colorScheme;
    final x = DictulaColors.of(context);
    return Center(
      child: Container(
        width: 96,
        height: 160,
        decoration: BoxDecoration(
          color: s.surfaceContainerHigh,
          borderRadius: BorderRadius.circular(DictulaRadius.lg),
          border: Border.all(color: s.outlineVariant),
        ),
        child: Column(
          mainAxisAlignment: MainAxisAlignment.center,
          children: [
            Container(
              width: 40,
              height: 40,
              decoration: BoxDecoration(
                shape: BoxShape.circle,
                color: s.surfaceContainer,
                border: Border.all(color: s.outline, width: 2),
              ),
            ),
            const SizedBox(height: DictulaSpace.s4),
            Container(
              width: DictulaSpace.s2,
              height: DictulaSpace.s2,
              decoration: BoxDecoration(shape: BoxShape.circle, color: x.statusUploaded),
            ),
          ],
        ),
      ),
    );
  }
}

class _Gesture extends StatelessWidget {
  const _Gesture({required this.flow, required this.onLater});
  final PairingFlow flow;
  final VoidCallback onLater;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final s = Theme.of(context).colorScheme;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        const _Head(
          step: 0,
          title: 'Dictula koppeln',
          text:
              'Drücke den Knopf am Gerät dreimal kurz hintereinander. Die grüne LED blinkt dann '
              'zwei Minuten lang, so lange ist das Gerät bereit zum Koppeln.',
        ),
        const SizedBox(height: DictulaSpace.s8),
        const _DeviceIllustration(),
        const SizedBox(height: DictulaSpace.s6),
        Text(
          'Bluetooth und „Geräte in der Nähe“ müssen erlaubt sein.',
          style: t.bodySmall?.copyWith(color: s.onSurfaceVariant),
          textAlign: TextAlign.center,
        ),
        const Spacer(),
        _Bottom(
          children: [
            FilledButton.icon(
              onPressed: flow.search,
              icon: const Icon(Icons.bluetooth_rounded),
              label: const Text('Gerät suchen'),
            ),
            TextButton(onPressed: onLater, child: const Text('Später')),
          ],
        ),
      ],
    );
  }
}

class _Found extends StatelessWidget {
  const _Found({required this.flow});
  final PairingFlow flow;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final s = Theme.of(context).colorScheme;
    final searching = flow.step == PairingStep.searching;
    final pairing = flow.step == PairingStep.pairing;
    final devices = pairing ? [flow.selected!] : flow.found;
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        _Head(
          step: 1,
          title: searching ? 'Suche Dictula …' : 'Gerät gefunden',
          text: searching
              ? 'Das Gerät ist nach dem Dreifachklick zwei Minuten lang sichtbar.'
              : 'Tippe auf dein Dictula. Android fragt einmal nach, ob gekoppelt werden soll.',
        ),
        const SizedBox(height: DictulaSpace.s6),
        if (searching) const LinearProgressIndicator(),
        for (final d in devices)
          Padding(
            padding: const EdgeInsets.only(bottom: DictulaSpace.s2),
            child: Card(
              clipBehavior: Clip.antiAlias,
              child: ListTile(
                leading: Icon(Icons.mic_none_rounded, color: s.primary),
                title: Text(d.name),
                subtitle: Text(pairing ? 'Kopple …' : '${_signal(d.rssi)} · bereit zum Koppeln'),
                trailing: pairing
                    ? const SizedBox.square(dimension: 24, child: CircularProgressIndicator(strokeWidth: 3))
                    : Icon(Icons.chevron_right_rounded, color: s.onSurfaceVariant),
                onTap: pairing ? null : () => flow.pair(d),
              ),
            ),
          ),
        if (pairing) ...[
          const SectionLabel('STATUS'),
          Card(
            child: Padding(
              padding: const EdgeInsets.all(DictulaSpace.s4),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  Text('Kopple …', style: t.titleMedium),
                  const SizedBox(height: DictulaSpace.s3),
                  const LinearProgressIndicator(),
                  const SizedBox(height: DictulaSpace.s2),
                  Text(
                    'Verbindung verschlüsselt, Schlüssel werden gespeichert',
                    style: t.bodySmall?.copyWith(color: s.onSurfaceVariant),
                  ),
                ],
              ),
            ),
          ),
        ],
        const Spacer(),
        _Bottom(
          children: [OutlinedButton(onPressed: flow.cancel, child: const Text('Abbrechen'))],
        ),
      ],
    );
  }

  static String _signal(int rssi) => rssi >= -70
      ? 'Signal gut'
      : rssi >= -85
      ? 'Signal mittel'
      : 'Signal schwach';
}

class _Done extends StatelessWidget {
  const _Done({required this.flow, required this.onDone});
  final PairingFlow flow;
  final VoidCallback onDone;

  @override
  Widget build(BuildContext context) {
    final s = Theme.of(context).colorScheme;
    final name = flow.selected?.name ?? 'Dictula';
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        const _StepDots(2),
        const SizedBox(height: DictulaSpace.s6),
        Center(
          child: Container(
            width: 64,
            height: 64,
            decoration: BoxDecoration(shape: BoxShape.circle, color: s.primaryContainer),
            child: Icon(Icons.check_rounded, color: s.onPrimaryContainer, size: 32),
          ),
        ),
        const SizedBox(height: DictulaSpace.s4),
        _Head(step: 2, center: true, title: 'Gekoppelt', text: '$name ist verbunden. Die Uhrzeit wurde übertragen.'),
        const SizedBox(height: DictulaSpace.s6),
        Expanded(
          child: ListView(
            children: const [
              SectionLabel('CLOUD-ABLAGE (OPTIONAL)'),
              _PlaceholderField(label: 'Endpoint', hint: 'https://<konto>.r2.cloudflarestorage.com'),
              _PlaceholderField(label: 'Bucket', hint: 'dictula-inbox'),
              _PlaceholderField(
                label: 'Zugangsschlüssel',
                hint: 'R2-API-Token',
                help: 'Einrichten über Einstellungen → Cloud-Ablage (Schlüssel werden verschlüsselt gespeichert).',
              ),
            ],
          ),
        ),
        _Bottom(
          children: [FilledButton(onPressed: onDone, child: const Text('Fertig'))],
        ),
      ],
    );
  }
}

/// R2-Felder bis Task_18 ohne Funktion.
class _PlaceholderField extends StatelessWidget {
  const _PlaceholderField({required this.label, required this.hint, this.help});
  final String label;
  final String hint;
  final String? help;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    return Padding(
      padding: const EdgeInsets.only(bottom: DictulaSpace.s4),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(label, style: t.labelMedium),
          const SizedBox(height: DictulaSpace.s1),
          TextField(
            enabled: false,
            decoration: InputDecoration(hintText: hint, helperText: help, helperMaxLines: 2),
          ),
        ],
      ),
    );
  }
}

class _Failed extends StatelessWidget {
  const _Failed({required this.flow});
  final PairingFlow flow;

  @override
  Widget build(BuildContext context) {
    final (title, text, bannerTitle, bannerText) = switch (flow.failure) {
      PairingFailure.windowClosed => (
        'Kopplung fehlgeschlagen',
        'Das Pairing-Fenster am Gerät war geschlossen. Drücke den Knopf erneut dreimal kurz und '
            'versuche es noch einmal.',
        'Gerät lehnt neue Kopplung ab',
        'Aus Sicherheitsgründen koppelt Dictula nur direkt nach der Knopf-Geste.',
      ),
      PairingFailure.notFound => (
        'Kein Dictula gefunden',
        'Drücke den Knopf am Gerät dreimal kurz. Dann ist es zwei Minuten lang sichtbar.',
        'Gerät nicht in Reichweite',
        'Halte das Handy in die Nähe des Geräts.',
      ),
      PairingFailure.bluetoothOff => (
        'Bluetooth ist aus',
        'Schalte Bluetooth in den Schnelleinstellungen ein und versuche es noch einmal.',
        'Bluetooth ausgeschaltet',
        'Ohne Bluetooth kann die App das Gerät nicht finden.',
      ),
      PairingFailure.permissionDenied => (
        'Berechtigung fehlt',
        'Erlaube „Geräte in der Nähe“ für Dictula in den App-Einstellungen.',
        'Zugriff auf Bluetooth verweigert',
        'Die App braucht die Berechtigung nur, um dein Dictula zu finden.',
      ),
      _ => (
        'Kopplung fehlgeschlagen',
        'Etwas ist schiefgegangen. Versuche es noch einmal.',
        'Unerwarteter Fehler',
        'Wenn das wieder passiert, starte das Gerät neu.',
      ),
    };
    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: [
        _Head(step: 1, title: title, text: text),
        const SizedBox(height: DictulaSpace.s6),
        ErrorBanner(title: bannerTitle, text: bannerText),
        const Spacer(),
        _Bottom(
          children: [
            FilledButton.icon(
              onPressed: flow.search,
              icon: const Icon(Icons.bluetooth_rounded),
              label: const Text('Erneut versuchen'),
            ),
            TextButton(onPressed: flow.cancel, child: const Text('Zurück')),
          ],
        ),
      ],
    );
  }
}
