// Task_28: Modell für das Entrauschen im Download-Katalog, nicht unter den Erkennungsmodellen.
import 'package:dictula/transcribe/model_manager.dart';
import 'package:flutter_test/flutter_test.dart';

void main() {
  test('DPDFNet baseline aus dem sherpa-Release, mit Größe und SHA-256', () {
    final f = dpdfnetBaseline.files.single;
    expect(f.name, 'dpdfnet_baseline.onnx');
    expect(f.url, contains('k2-fsa/sherpa-onnx/releases/download/speech-enhancement-models/'));
    expect(f.size, 8791035);
    expect(f.sha256, 'debaf0e8893479fca91b8b4c1eae8db195aa8980ccc9012f5809fde2b738151a');
    expect(asrCatalog.map((s) => s.name), isNot(contains(dpdfnetBaseline.name)));
  });
}
