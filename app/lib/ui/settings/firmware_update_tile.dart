/// Zeile „Firmware-Update“ (Task_19) im abgenommenen Screen „Gerät & Energie“:
/// Datei wählen, Fortschritt wie die Sync-Karte, Ergebnis oder Fehler.
library;

import 'package:flutter/material.dart';

import '../../settings/firmware_update.dart';
import '../theme/theme.dart';

class FirmwareUpdateTile extends StatelessWidget {
  const FirmwareUpdateTile({super.key, required this.update});
  final FirmwareUpdate update;

  @override
  Widget build(BuildContext context) {
    final t = Theme.of(context).textTheme;
    final c = Theme.of(context).colorScheme;
    return ListenableBuilder(
      listenable: update,
      builder: (context, _) {
        final u = update;
        final busy = u.step == FirmwareStep.transferring || u.step == FirmwareStep.restarting;
        final String sub = switch (u.step) {
          FirmwareStep.idle => 'Neue Firmware (dictula.bin) über Bluetooth einspielen.',
          FirmwareStep.transferring =>
            '${(u.progress * 100).round()} % · ${u.kbPerSecond.toStringAsFixed(1).replaceAll('.', ',')} KB/s',
          FirmwareStep.restarting => 'Gerät startet neu und prüft die neue Firmware …',
          FirmwareStep.done => 'Aktualisiert: Build ${u.before} → ${u.after}',
          FirmwareStep.failed => u.message ?? 'Update fehlgeschlagen.',
        };
        return Padding(
          padding: const EdgeInsets.fromLTRB(DictulaSpace.s4, DictulaSpace.s3, DictulaSpace.s4, DictulaSpace.s4),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              Text('Firmware-Update', style: t.bodyLarge),
              const SizedBox(height: DictulaSpace.s1),
              Text(
                sub,
                style: t.bodyMedium?.copyWith(color: u.step == FirmwareStep.failed ? c.error : c.onSurfaceVariant),
              ),
              if (busy) ...[
                const SizedBox(height: DictulaSpace.s3),
                LinearProgressIndicator(value: u.step == FirmwareStep.restarting ? null : u.progress),
              ],
              if (!busy) ...[
                const SizedBox(height: DictulaSpace.s2),
                Align(
                  alignment: Alignment.centerLeft,
                  child: OutlinedButton(onPressed: update.run, child: const Text('Datei wählen')),
                ),
              ],
            ],
          ),
        );
      },
    );
  }
}
