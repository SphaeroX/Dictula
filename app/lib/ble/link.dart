/// Verbundener Bytestrom zum Gerät (BLE: Writes auf CMD, Notifications von RSP;
/// docs/protocol.md, Transport BLE). Tests ersetzen ihn durch ein simuliertes Gerät.
library;

import 'dart:typed_data';

abstract interface class ByteLink {
  /// Eingehende Bytes; endet, wenn die Verbindung abbricht.
  Stream<Uint8List> get incoming;

  /// Größter einzelner Write (ATT-MTU − 3).
  int get maxWrite;

  Future<void> write(Uint8List data);

  Future<void> close();
}
