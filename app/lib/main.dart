import 'package:flutter/material.dart';

import 'app.dart';
import 'ble/device_connection.dart';
import 'ble/device_registry.dart';
import 'ble/universal_ble_central.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  final central = UniversalBleCentral();
  runApp(DictulaApp(central: central, connection: DeviceConnection(central, DeviceRegistry())));
}
