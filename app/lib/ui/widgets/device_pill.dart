/// Geräte-Pille in der großen App-Bar: Punkt verbunden (status-uploaded), getrennt (outline).
library;

import 'package:flutter/material.dart';

import '../../ble/device_connection.dart';
import '../theme/theme.dart';

class DevicePill extends StatelessWidget {
  const DevicePill({super.key, required this.connection, this.onTap});
  final DeviceConnection connection;
  final VoidCallback? onTap;

  @override
  Widget build(BuildContext context) {
    final s = Theme.of(context).colorScheme;
    final t = Theme.of(context).textTheme;
    final x = DictulaColors.of(context);
    return ListenableBuilder(
      listenable: connection,
      builder: (context, _) {
        final recording = (connection.status?.recording ?? 0) != 0;
        final (dot, label) = switch (connection.state) {
          LinkState.connected when recording => (x.record, '${connection.deviceName} · nimmt auf'),
          LinkState.connected => (x.statusUploaded, '${connection.deviceName} · verbunden'),
          LinkState.connecting => (s.outline, 'Verbinde …'),
          LinkState.none => (s.outline, 'Kein Gerät'),
          LinkState.disconnected => (s.outline, 'Nicht verbunden'),
        };
        return Material(
          color: s.surfaceContainer,
          shape: const StadiumBorder(),
          child: InkWell(
            customBorder: const StadiumBorder(),
            onTap: onTap,
            child: Padding(
              padding: const EdgeInsets.symmetric(horizontal: DictulaSpace.s3, vertical: DictulaSpace.s2),
              child: Row(
                mainAxisSize: MainAxisSize.min,
                children: [
                  Container(
                    width: DictulaSpace.s2,
                    height: DictulaSpace.s2,
                    decoration: BoxDecoration(shape: BoxShape.circle, color: dot),
                  ),
                  const SizedBox(width: DictulaSpace.s2),
                  Flexible(
                    child: Text(label, style: t.labelLarge, maxLines: 1, overflow: TextOverflow.ellipsis),
                  ),
                ],
              ),
            ),
          ),
        );
      },
    );
  }
}
