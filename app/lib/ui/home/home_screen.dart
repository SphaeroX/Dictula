/// Startscreen „Aufnahmen“ (große App-Bar mit Geräte-Pille). Liste und Sync folgen in Task_13;
/// bis dahin der abgenommene Leerzustand.
library;

import 'package:flutter/material.dart';

import '../../ble/device_connection.dart';
import '../theme/theme.dart';
import '../widgets/device_pill.dart';

class HomeScreen extends StatelessWidget {
  const HomeScreen({super.key, required this.connection, required this.onPair});
  final DeviceConnection connection;
  final VoidCallback onPair;

  @override
  Widget build(BuildContext context) {
    return Scaffold(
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
                  connection: connection,
                  onTap: () => connection.state == LinkState.none ? onPair() : connection.connect(),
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
          const SliverFillRemaining(hasScrollBody: false, child: _Empty()),
        ],
      ),
    );
  }

  void _settings(BuildContext context) {
    showModalBottomSheet<void>(
      context: context,
      builder: (ctx) => SafeArea(
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            ListTile(
              leading: const Icon(Icons.bluetooth_rounded),
              title: const Text('Neu koppeln'),
              subtitle: const Text('Dreifachklick am Gerät, dann suchen'),
              onTap: () {
                Navigator.pop(ctx);
                onPair();
              },
            ),
          ],
        ),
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
      padding: const EdgeInsets.all(DictulaSpace.s8),
      child: Column(
        mainAxisAlignment: MainAxisAlignment.center,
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
