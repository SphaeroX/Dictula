# Task_28: Entrauschen vor der Transkription

Stand 2026-12-16. Wann lesen: bevor du die Vorverarbeitung in `app/lib/transcribe/` baust oder änderst.

Kennzeichnung: **[V]** = selbst geprüft (Paketquelle gelesen, Datei geladen, am PC gemessen), **[Q]** = aus der genannten Quelle übernommen, **[A]** = Annahme oder Schluss, nicht gemessen.

## Kurzfassung

- sherpa-onnx 2.0.3 (in `app/pubspec.lock` festgelegt) bringt Entrauschen mit: Klasse `OfflineSpeechDenoiser` mit den Modellfamilien GTCRN, DPDFNet und VoxLock. Keine neue Abhängigkeit nötig. [V]
- **Volles Entrauschen verschlechtert das Transkript.** Über 16 Rauschbedingungen stieg die Wortfehlerrate von Parakeet von 15,8 % auf 29,0 % (GTCRN) bzw. 24,5 % (DPDFNet2), obwohl das Signal messbar sauberer wurde (SI-SDR +7 bis +13 dB). Das deckt sich mit der Literatur. [V]
- Brauchbar ist nur **gedämpftes** Entrauschen: DPDFNet mit `attenuationLimitDb = 12` (25 % des Originals bleiben beigemischt). Damit sinkt die Fehlerrate bei sehr lautem Rauschen (≤ 0 dB) leicht, bei 5 dB und mehr bleibt sie etwa gleich. [V]
- **Gewählt:** `dpdfnet_baseline.onnx` (8,8 MB, Apache-2.0), `attenuationLimitDb = 12`, 1 Thread.
- **Standard: aus.** Wenn eingeschaltet, wird nur entrauscht, wenn die geschätzte SNR der Aufnahme unter 10 dB liegt (Abschnitt 4).
- Der Segment-Piepton braucht keine Sonderbehandlung (Abschnitt 5).
- Die Messung beruht auf einem einzigen synthetischen Satz (16 Wörter) mit synthetischem Rauschen. Sie zeigt die Richtung, nicht die Größe des Effekts. Die Abnahme am Handy mit echten Aufnahmen bleibt nötig.

## 1. Was sherpa-onnx 2.0.3 bietet

### Modelle

Alle Dateien liegen im GitHub-Release `speech-enhancement-models` von k2-fsa/sherpa-onnx. Größen und SHA-256 am 2026-12-16 geladen und nachgerechnet [V]; Lizenzen laut GitHub- bzw. Hugging-Face-API [V].

| Modell | Datei | Größe | Lizenz | Rate | Zweck |
|---|---|---|---|---|---|
| GTCRN | `gtcrn_simple.onnx` | 535 638 B | MIT | 16 kHz | sehr kleines Rauschfilter (48 k Parameter) |
| DPDFNet baseline | `dpdfnet_baseline.onnx` | 8 791 035 B | Apache-2.0 | 16 kHz | Rauschfilter, schnellste Stufe |
| DPDFNet2 / 4 / 8 | `dpdfnet2.onnx` / `dpdfnet4.onnx` / `dpdfnet8.onnx` | 10,2 / 11,7 / 14,6 MB | Apache-2.0 | 16 kHz | wie oben, mehr Rechenaufwand |
| DPDFNet2 48 kHz | `dpdfnet2_48khz_hr.onnx` | 10,6 MB | Apache-2.0 | 48 kHz | für Wiedergabe, nicht für ASR |
| VoxLock int8 | `enroll.onnx` + `chunk_int8.onnx` | 12,5 + 66,6 MB | Apache-2.0 | 16 kHz | hält die Stimme eines Sprechers, entfernt andere Stimmen |

SHA-256 der gewählten Datei `dpdfnet_baseline.onnx`: `debaf0e8893479fca91b8b4c1eae8db195aa8980ccc9012f5809fde2b738151a` (stimmt mit dem `digest` der GitHub-API überein). Zum Vergleich `gtcrn_simple.onnx`: `e77603ac0c23dac3227dd2d7135b3a585cbee2679048aecfa886657d3ae1b534`.

Die DPDFNet-Dateien bei Hugging Face (`Ceva-IP/DPDFNet`, Ordner `onnx/`) haben andere Größen und Prüfsummen als die im sherpa-Release. Für sherpa-onnx nur die Dateien aus dem sherpa-Release verwenden. [V]

### Dart-API

Gelesen in `%LOCALAPPDATA%\Pub\Cache\hosted\pub.dev\sherpa_onnx-2.0.3\lib\src\offline_speech_denoiser.dart` und `offline_speech_denoiser_config.dart`, am PC über die Windows-DLL aus `sherpa_onnx_windows-2.0.3` ausgeführt. [V]

```dart
final d = so.OfflineSpeechDenoiser(
  so.OfflineSpeechDenoiserConfig(
    model: so.OfflineSpeechDenoiserModelConfig(
      dpdfnet: so.OfflineSpeechDenoiserDpdfNetModelConfig(model: pfad, attenuationLimitDb: 12),
      numThreads: 1,
      debug: false, // Vorgabe ist true
    ),
  ),
);
final so.DenoisedAudio out = d.run(samples: float32, sampleRate: 16000); // out.samples, out.sampleRate
d.free();
```

- Weitere Felder von `OfflineSpeechDenoiserModelConfig`: `gtcrn` (`OfflineSpeechDenoiserGtcrnModelConfig(model:)`), `voxlock` (`OfflineSpeechDenoiserVoxLockModelConfig(enrollModel:, chunkModel:, voiceSample:)`), `provider` (Vorgabe `'cpu'`). Genau eine Familie setzen.
- `d.sampleRate` liefert die Rate des Modells (16000).
- Es gibt auch `OnlineSpeechDenoiser` (`run`, `flush`, `reset`) für Streaming. Für Dictula nicht nötig; `attenuationLimitDb` wirkt dort nicht. [Q: sherpa-Doku]
- `attenuationLimitDb`: mischt das verrauschte Spektrum mit dem Gewicht 10^(−L/20) zurück. 12 dB ≙ 0,251; 0 schaltet die Grenze ab. [Q: sherpa-Doku]

### Eigenheiten (am PC über die Dart-API gemessen) [V]

- **GTCRN kürzt die Ausgabe** auf ein Vielfaches von 256 Samples: 165 440 → 165 376, 16 000 → 15 872, 100 → 0. DPDFNet gibt die Länge unverändert zurück, liefert aber bei 0 oder 100 Samples Eingabe 640 Samples. Die Hülle muss also immer auf die Eingangslänge bringen (auffüllen oder abschneiden).
- Kein Zeitversatz zwischen Ein- und Ausgabe (Kreuzkorrelation: 0 Samples bei allen Modellen).
- Fehlt die Modelldatei, wirft der Konstruktor `Exception: Failed to create offline speech denoiser`. `run` wirft nicht, kann aber ein leeres Ergebnis liefern (`samples.length == 0`, `sampleRate == 0`).
- Das Ergebnis ist deterministisch (zwei Läufe bitgleich).
- **Einschwingen:** Nach einem Neustart des Modells ist die erste halbe Sekunde schlecht entrauscht (SI-SDR des Abschnitts 7,8 dB im durchlaufenden Betrieb, −7,8 dB direkt nach einem Schnitt, DPDFNet2). Wer in Stücken rechnet, braucht Vorlauf (Abschnitt 7).
- Mehr Threads bringen nichts (1/2/4 Threads: gleicher Echtzeitfaktor).

## 2. Messung am PC

### Aufbau

- Referenz: `tests/vectors/asr/diktat_tts_de.wav` (synthetische Stimme, 10,3 s, 16 Wörter). Keine echte Aufnahme.
- Rauschen, synthetisch: weiß, rosa (1/f), „Wind“ (Tiefpass 300 Hz mit langsam schwankender Stärke), „Babble“ (sechs rückwärts gespielte, im Tempo veränderte Kopien der Referenz: sprachähnlich, ohne Wörter).
- SNR: Leistung der Sprache in aktiven 20-ms-Rahmen gegen mittlere Rauschleistung.
- **SI-SDR** gegen die saubere Referenz: mit a = ⟨y, s⟩ / ⟨s, s⟩ ist SI-SDR = 10·log10(‖a·s‖² / ‖y − a·s‖²). Der Gewinn ist SI-SDR nach dem Entrauschen minus SI-SDR der Mischung.
- WER: Kleinschreibung, Satzzeichen entfernt, „2“ = „zwei“. Erkennung mit Parakeet-TDT v3 int8 und Canary-180M-Flash int8 (wie in der App), Python-Paket `sherpa-onnx` 2.0.3.
- Rechner: Intel Core i9-13900HX, Windows 11. Skripte und Ergebnisse liegen nur im Scratch-Ordner, nicht im Repo.

### Signalqualität (ein Durchlauf je Zeile, SI-SDR in dB)

| Rauschen, SNR | Mischung | GTCRN | DPDFNet baseline | DPDFNet2 | DPDFNet4 | VoxLock |
|---|---|---|---|---|---|---|
| weiß 0 dB | −2,1 | 11,1 | 9,9 | 10,0 | 10,1 | −9,8 |
| weiß 5 dB | 2,9 | 14,2 | 11,2 | 11,2 | 11,3 | −7,6 |
| rosa 0 dB | −1,7 | 5,7 | 9,8 | 9,9 | 10,1 | −18,9 |
| rosa 5 dB | 3,2 | 9,5 | 11,3 | 11,4 | 11,5 | −13,5 |
| Wind 0 dB | −2,2 | 5,9 | 8,3 | 8,5 | 8,6 | 6,6 |
| Wind 5 dB | 2,9 | 10,2 | 10,4 | 10,5 | 10,6 | 10,5 |
| ohne Rauschen | – | 35,4 | 13,3 | 13,5 | 13,3 | 41,4 |

- GTCRN und DPDFNet verbessern das Signal bei stationärem Rauschen um 7 bis 13 dB.
- DPDFNet verändert auch saubere Sprache (nur 13 dB SI-SDR ohne Rauschen). Die Erkennung blieb dabei fehlerfrei.
- VoxLock versagt bei Rauschen über der Sprache: Es findet in den ersten 15 s keine saubere Stimmprobe und löscht dann die Sprache.

### Rechenzeit

Echtzeitfaktor (Rechenzeit / Audiodauer), 1 Thread, zwei Messläufe, Bereich: [V]

| Modell | PC (i9-13900HX) | Handy, geschätzt [A] |
|---|---|---|
| GTCRN | 0,04 – 0,07 | 0,1 – 0,3 |
| DPDFNet baseline | 0,055 – 0,08 | 0,1 – 0,3 |
| DPDFNet2 | 0,12 – 0,20 | 0,25 – 0,8 |
| DPDFNet4 | 0,18 – 0,28 | 0,4 – 1,1 |
| VoxLock int8 | 0,39 | 0,8 – 1,6 |

Über die Dart-API (Windows-DLL): GTCRN 0,043, DPDFNet baseline 0,054. Laden des Modells: unter 0,15 s, VoxLock 1,3 s.

Annahme für das Handy: Ein Kern des Pixel 11 ist bei dieser Art Rechnung 2- bis 4-mal langsamer als ein Kern des PCs. Das ist nicht gemessen. Für eine laute 5-Minuten-Notiz hieße das mit DPDFNet baseline 30 bis 95 s zusätzlich. Zum Vergleich nennt der GTCRN-Autor 0,07 auf einem Core i5-12400. [Q]

### Wortfehlerrate

Mittel über 3 Rausch-Startwerte, in %, jeweils Parakeet / Canary. „+12 dB“ heißt: 25 % des verrauschten Signals bleiben beigemischt (bei GTCRN in der Messung von Hand: `0,749·entrauscht + 0,251·Original`; bei DPDFNet über `attenuationLimitDb = 12`). [V]

| Rauschen, SNR | ohne | GTCRN | GTCRN +12 dB | DPDFNet2 | DPDFNet2 +12 dB |
|---|---|---|---|---|---|
| weiß −5 dB | 44 / 71 | 106 / 117 | 46 / 56 | 67 / 133 | 35 / 65 |
| weiß 0 dB | 15 / 38 | 31 / 79 | 21 / 31 | 48 / 73 | 15 / 25 |
| weiß 5 dB | 6 / 15 | 15 / 27 | 10 / 12 | 17 / 33 | 10 / 10 |
| weiß 10 dB | 0 / 2 | 4 / 12 | 2 / 2 | 0 / 10 | 0 / 4 |
| rosa −5 dB | 33 / 58 | 73 / 106 | 35 / 50 | 62 / 142 | 21 / 35 |
| rosa 0 dB | 2 / 15 | 10 / 50 | 8 / 25 | 8 / 29 | 6 / 21 |
| rosa 5 dB | 0 / 6 | 10 / 10 | 2 / 2 | 0 / 8 | 0 / 6 |
| rosa 10 dB | 0 / 0 | 4 / 4 | 0 / 2 | 0 / 0 | 0 / 2 |
| Wind −5 bis 10 dB | 0 / 0 | 0 / ≤2 | 0 / 0 | ≤2 / ≤8 | 0 / 0 |
| Babble −5 dB | 100 / 100 | 100 / 100 | 100 / 100 | 104 / 100 | 100 / 100 |
| Babble 0 dB | 52 / 90 | 98 / 100 | 52 / 90 | 77 / 85 | 38 / 69 |
| Babble 5 dB | 0 / 10 | 12 / 15 | 0 / 8 | 6 / 6 | 0 / 0 |
| Babble 10 dB | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |
| **Mittel alle 16** | **15,8 / 25,3** | 29,0 / 38,9 | 17,3 / 23,7 | 24,5 / 39,3 | **14,1 / 21,1** |
| Mittel ≤ 0 dB | 30,7 / 46,3 | 52,3 / 69,3 | 32,8 / 44,0 | 46,1 / 71,4 | 26,8 / 39,3 |
| Mittel ≥ 5 dB | 0,8 / 4,2 | 5,7 / 8,6 | 1,8 / 3,4 | 2,9 / 7,3 | 1,3 / 2,9 |

Zweiter Durchlauf zur Modell- und Grenzwertwahl (weiß, rosa, Babble bei −5, 0, 5 dB; Mittel über 9 Bedingungen, 3 Startwerte): [V]

| Variante | Parakeet | Canary | Parakeet nur 5 dB | Canary nur 5 dB |
|---|---|---|---|---|
| ohne | 28,0 | 44,7 | 2,1 | 10,4 |
| DPDFNet baseline, 12 dB | 26,2 | 36,8 | 3,5 | 10,4 |
| DPDFNet2, 6 dB | 23,4 | 38,6 | 2,8 | 6,2 |
| DPDFNet2, 12 dB | 25,0 | 36,8 | 3,5 | 5,5 |
| DPDFNet2, 18 dB | 28,2 | 36,8 | 5,6 | 6,9 |
| DPDFNet4, 12 dB | 27,1 | 37,3 | 4,2 | 9,7 |

Lesart:

- Die robusten Modelle kommen mit Rauschen allein gut zurecht: Parakeet ist bei rosa Rauschen bis 0 dB und bei Wind bis −5 dB fast fehlerfrei.
- Volles Entrauschen schadet in fast jeder Zeile. Der SI-SDR-Gewinn sagt nichts über die Erkennung aus.
- Mit 12 dB Grenze ist das Ergebnis bei ≥ 5 dB etwa neutral und bei ≤ 0 dB etwas besser (Parakeet 30,7 → 26,8 %, Canary 46,3 → 39,3 %). Canary profitiert mehr als Parakeet.
- Zwischen baseline, 2 und 4 liegt kein Unterschied außerhalb der Streuung (eine Zelle = 48 Wörter, ein Fehler = 2,1 Prozentpunkte). Deshalb das schnellste Modell.
- VoxLock (ein Durchlauf): bei weißem und rosa Rauschen bis 5 dB 100 % Fehler. Bei Babble 0 dB half es deutlich (Parakeet 69 → 31 %, Canary 100 → 38 %).

Grenzen der Messung: ein Satz, eine synthetische Stimme, synthetisches Rauschen, kein Weg über Mikrofon, Geräte-DSP und Opus mit 16 kbit/s. Echte Aufnahmen können sich anders verhalten.

## 3. Literatur

- Chondhekar u. a., „When De-noising Hurts“ (arXiv 2512.17562): MetricGAN+ vor Whisper, Parakeet, Gemini Flash 2.0 und Parrotlet-a, 500 medizinische Aufnahmen, 9 Rauschbedingungen. Das verrauschte Original war in allen 40 Konfigurationen besser; die Fehlerrate (semWER) stieg um 1,1 bis 46,6 Prozentpunkte. [Q: Abstract]
- arXiv 2603.04710: SAM-Audio vor Whisper verschlechtert WER und CER in jeder geprüften Kombination, bei größeren Whisper-Modellen stärker. [Q: Suchzusammenfassung, Volltext nicht gelesen]
- Iwamoto u. a., „How Bad Are Artifacts?“ (arXiv 2201.06685, Interspeech 2022): Die Verschlechterung kommt von Artefakten des Entrauschers, nicht vom Restrauschen. Das verrauschte Signal anteilig zurückzumischen („Observation Adding“) verringert die Artefakte und verbessert die Erkennung. Fortsetzung: Ochiai u. a., arXiv 2404.14860. [Q: Abstract]

Die eigene Messung passt dazu: volles Entrauschen schadet, Zurückmischen macht es neutral bis leicht nützlich. `attenuationLimitDb` ist genau dieses Zurückmischen.

## 4. Empfehlung: Standard und Bedingung

**Standard: aus.** Gründe: Bei üblichem Rauschen (≥ 5 dB) gibt es keinen Gewinn, bei Parakeet eher einen kleinen Verlust (2,1 → 3,5 %). Der Gewinn bei ≤ 0 dB ist klein und nur an einem Satz gemessen. Dazu kommen Rechenzeit und 9 MB Download.

**Wenn eingeschaltet: nur bei lauter Aufnahme.** Das schützt das Akzeptanzkriterium „keine merkliche Verschlechterung bei ruhiger Umgebung“ und spart Rechenzeit.

Einfache SNR-Schätzung (reines Dart, ein Durchlauf über die 16-kHz-Samples):

1. Mittlere Leistung je 20-ms-Rahmen (320 Samples) berechnen, Rahmen aufsteigend sortieren.
2. N = Wert beim 10. Perzentil (Rauschboden in Sprechpausen), S = Wert beim 90. Perzentil.
3. `snrEst = 10·log10(max(S − N, ε) / N)`; bei N = 0 (digitale Stille) gilt die Aufnahme als sauber.

Gemessen an der Referenz mit weißem Rauschen (SNR über die ganze Datei): 0 dB → 5,2; 5 → 10,2; 10 → 15,1; 20 → 25,1. Die Schätzung liegt gleichmäßig etwa 5 dB über dem wahren Wert. Bei rosa Rauschen, Wind und Babble lag sie 6 bis 9 dB über der SNR der aktiven Rahmen. [V]

**Schwelle: entrauschen, wenn `snrEst < 10 dB`** (entspricht etwa 0 bis 5 dB wahrer SNR). Das ist aus der Messung abgeleitet, nicht an echten Aufnahmen geprüft. [A] Die Schätzung braucht Sprechpausen: Bei pausenloser Sprache schätzt sie zu niedrig und entrauscht dann öfter als nötig. Die Schwelle gehört als benannte Konstante in den Code.

## 5. Segment-Piepton

Der Ton (Task_26): 150 ms Sinus 880 Hz, Amplitude 6000 (≈ −15 dBFS), 10 ms Rampen.

Pegel bei 880 Hz im Tonfenster nach dem Entrauschen (Eingang −14,8 dBFS): [V]

| Umgebung | GTCRN | DPDFNet baseline | DPDFNet2 | VoxLock |
|---|---|---|---|---|
| ohne Rauschen | −43,1 | −97,7 | −90,3 | −41,4 |
| rosa 5 dB | −27,5 | −49,1 | −66,2 | −18,6 |
| rosa 0 dB | −22,1 | −43,9 | −60,7 | −26,6 |

- Die Entrauscher behandeln den Ton als Störung und dämpfen ihn. Mit `attenuationLimitDb = 12` bleibt er rechnerisch etwa 12 dB leiser als im Original hörbar. [A]
- Im Transkript taucht der Ton nie auf: Mit Ton zwischen zwei Satzhälften war die Erkennung ohne Rauschen bei beiden Modellen fehlerfrei, mit und ohne Entrauscher, ohne eingefügtes Wort. [V]
- Folge: keine Sonderbehandlung. Der Ton wird weder vorher herausgeschnitten noch geschützt.

## 6. Alternativen

- **RNNoise, DeepFilterNet:** nicht nötig. sherpa-onnx deckt den Bedarf ab; DPDFNet ist eine Weiterentwicklung von DeepFilterNet2 [Q: arXiv 2512.16420]. Eine neue native Abhängigkeit (FFI, Build je ABI) wäre nicht zu begründen.
- **GTCRN:** 0,5 MB, etwas schneller. Mit Zurückmischen von Hand kam es auf ähnliche Werte (Mittel 17,3 / 23,7 gegen 14,1 / 21,1 bei DPDFNet2). Ersatz, falls DPDFNet am Handy zu langsam ist. Dann Längenkürzung beachten.
- **VoxLock („Stimme isolieren“):** das einzige Modell, das fremde Stimmen entfernt. Nicht aufgenommen: 79 MB, am Handy voraussichtlich nicht schneller als Echtzeit, und es zerstört die Aufnahme bei Rauschen. Wenn der Nutzer Stimmengewirr gezielt angehen will, ist das ein eigener Task (eigene Einstellung, Stimmprobe des Nutzers über `voiceSample`, Messung mit echten Aufnahmen).

## 7. Entwurf

**Ort in der Kette.** Im Isolate von `transcribeWithSpecSync` (`app/lib/transcribe/sherpa_engine.dart`), nach Dekodieren und 48→16 kHz, **vor** `splitForAsr`. Nicht je Segment nach dem Schnitt, weil das Modell nach jedem Neustart eine halbe Sekunde einschwingt.

```
Ogg Opus / WAV → 16 kHz Float32 → [Einstellung an? Modell da? snrEst < 10 dB?] → Entrauscher → splitForAsr → Erkennung
```

**Neue Datei `app/lib/transcribe/denoise.dart`:**

- `double estimateSnrDb(Float32List x)`: reine Funktion (Abschnitt 4).
- `typedef DenoiseFn = Float32List Function(Float32List samples);`
- `Float32List denoiseGuarded(Float32List x, DenoiseFn fn)`: fängt jede Exception, bringt die Ausgabe auf `x.length` (mit Nullen auffüllen oder abschneiden), gibt bei leerer Ausgabe oder NaN das Original zurück.
- Lange Notizen in Blöcken von 60 s mit 2 s Vorlauf rechnen (Vorlauf mitrechnen, sein Ergebnis verwerfen). Grund: `run` kopiert die ganze Aufnahme mehrfach; 60 min sind 230 MB je Kopie. [A]
- `DenoiseFn sherpaDenoiser(String modelPath)`: baut `so.OfflineSpeechDenoiser` wie in Abschnitt 1, ruft `run(samples:, sampleRate: 16000)`, prüft `out.sampleRate == 16000`, am Ende `free()`.

**Aufruf.** `transcribeWithSpecSync` und `transcribeWithSpec` bekommen einen optionalen Parameter `denoiseModel` (Pfad oder `null`). `DeviceSpeechEngine.transcribe` setzt ihn nur, wenn die Einstellung an ist und `models.isReady(dpdfnetBaseline)` gilt. Für Tests nimmt die Kette statt des Pfads eine `DenoiseFn` entgegen (Fake).

**Katalog.** Eigene Konstante in `model_manager.dart`, nicht in `asrCatalog` (kein wählbares Erkennungsmodell). `ModelManager.ensure`/`isReady` passen unverändert:

```dart
const dpdfnetBaseline = AsrModelSpec(
  name: 'dpdfnet-baseline',
  label: 'Rauschfilter',
  files: [
    ModelFile(
      'dpdfnet_baseline.onnx',
      'https://github.com/k2-fsa/sherpa-onnx/releases/download/speech-enhancement-models/dpdfnet_baseline.onnx',
      8791035,
      'debaf0e8893479fca91b8b4c1eae8db195aa8980ccc9012f5809fde2b738151a',
    ),
  ],
);
```

Die URL leitet per 302 auf `release-assets.githubusercontent.com` um; `HttpClient` folgt dem. [V]

**Einstellung.** Screen „Spracherkennung“, `SwitchListTile` „Rauschen vor dem Transkript entfernen“, Untertitel etwa „Nur bei lauten Aufnahmen. Lädt einmalig 9 MB.“ SharedPreferences-Schlüssel `denoise_before_asr`, Vorgabe `false`. Einschalten startet den Download; solange das Modell fehlt, läuft die Transkription ohne Entrauschen. `SwitchListTile` ist im Design vorhanden (`docs/design.md`); die neue Zeile dort nachtragen. Vorhandene Transkripte werden beim Umschalten nicht neu erzeugt.

**Diagnose (empfohlen).** Im Frontmatter des Transkripts `denoise: dpdfnet-baseline | skipped | failed | off` und `snr_est_db`. So lässt sich die Schwelle später an echten Aufnahmen prüfen. Dafür muss `SpeechEngine.transcribe` mehr als den Text zurückgeben; Umfang im Task abwägen.

**Bereinigte Fassung abspielen: nicht umsetzen.** Billig ist es nicht: Die bereinigte Fassung müsste als WAV abgelegt (1,9 MB je Minute) oder vor dem Abspielen neu gerechnet werden. Außerdem ist das Ergebnis für die Erkennung abgestimmt (25 % Rauschen bleiben), nicht fürs Ohr.

## 8. Testorakel

### Reine Dart-Tests (`tests/app/test/transcribe/denoise_test.dart`, ohne Modell)

1. Einstellung aus → die `DenoiseFn` wird nicht aufgerufen, die Erkennung bekommt die unveränderten Samples.
2. Einstellung an, Modell vorhanden, `snrEst < 10` → genau ein Durchlauf über die ganze Aufnahme.
3. Einstellung an, `snrEst ≥ 10` → kein Aufruf.
4. Einstellung an, Modell nicht geladen → kein Aufruf, Transkription läuft.
5. `DenoiseFn` wirft → Transkription läuft mit dem Original, kein Fehlversuch in `transcribe_errors.json`.
6. Länge: Ausgabe 64 Samples kürzer → mit Nullen auf Eingangslänge gebracht; länger → abgeschnitten; leer → Original. Abtastrate bleibt 16 000.
7. Blockweise Rechnung: 150 s Eingabe → 3 Aufrufe, jeder ≤ 62 s, Gesamtlänge gleich der Eingabe.
8. `estimateSnrDb` an einem synthetischen Signal (10 × [0,4 s Ton 150 Hz mit 5 Obertönen, Spitze 0,3; 0,2 s Pause], weißes Rauschen aus xorshift32, Startwert 28, SNR über die ganze Datei): gemessen 0 dB → 2,4; 10 dB → 12,0; 20 dB → 21,9. Erwartung: Schätzung = SNR + 2 dB ± 2 dB; ohne Rauschen > 60 dB oder unendlich. [V mit Python-Prototyp]

### Fixture mit echtem Modell (übersprungen ohne Modell, wie die ASR-Integrationstests)

- Aufruf: `DICTULA_DENOISE_MODEL=<Pfad zu dpdfnet_baseline.onnx> flutter test test/transcribe/denoise_integration_test.dart`; Bibliothek wie in `sherpa_integration_test.dart` (`hostLibrary()`).
- Eingabe: `tests/vectors/asr/diktat_tts_de.wav` (liegt schon im Repo, synthetisch) plus weißes Rauschen, im Test erzeugt: xorshift32 (Startwert 28, Schritte `s ^= s<<13; s ^= s>>17; s ^= s<<5` auf 32 Bit), Wert `s / 2³¹ − 1`, skaliert auf **0 dB SNR über die ganze Datei**. Keine neue Audiodatei nötig.
- Gemessen über die Dart-API (Startwerte 28, 1, 7): [V]

| Modell | SI-SDR vorher | nachher | Gewinn |
|---|---|---|---|
| DPDFNet baseline, 12 dB (gewählt) | −0,03 … 0,02 | 8,26 … 8,29 | 8,3 dB |
| DPDFNet baseline, ohne Grenze | 0,0 | 9,3 | 9,3 dB |
| GTCRN | 0,0 | 12,4 | 12,4 dB |

- **Geforderter Mindestgewinn: 5 dB SI-SDR** mit dem gewählten Modell und `attenuationLimitDb = 12`. Das lässt gut 3 dB Abstand zur Messung und fällt sicher durch, wenn der Entrauscher nichts tut (Gewinn 0) oder die Grenze falsch gesetzt ist.
- Zusätzlich im selben Test: Ausgabelänge = Eingabelänge (165 440), `sampleRate == 16000`, fehlende Modelldatei → Exception, die `denoiseGuarded` abfängt.
- Ein WER-Vergleich als automatischer Test lohnt nicht: Der Unterschied liegt innerhalb der Streuung eines 16-Wörter-Satzes.

### Am Handy (Nutzer)

Notiz in lauter Umgebung, Transkript mit und ohne Einstellung vergleichen; `realtime_factor` im Frontmatter mit und ohne notieren. Dasselbe mit einer ruhigen Aufnahme: Das Transkript darf sich nicht verschlechtern.

## Risiken und offene Punkte

- Nutzen unsicher: Die Messung zeigt nur einen kleinen Gewinn bei sehr lautem Rauschen. Es kann sein, dass der Nutzer am Handy keinen Unterschied sieht. Dann bleibt die Einstellung aus; der Aufwand ist klein.
- Die SNR-Schwelle (10 dB) ist nicht an echten Aufnahmen geprüft. Geräte-DSP und Opus können den Rauschboden in Pausen verändern.
- Rechenzeit am Handy ist geschätzt, nicht gemessen.
- Das Modell kommt von einem GitHub-Release ohne Versionsbindung. Wird die Datei dort ersetzt, schlägt die Prüfsumme fehl; die Transkription läuft dann ohne Entrauschen weiter.
- Stimmengewirr löst dieses Modell nicht (Babble 0 dB bleibt bei 38 bis 52 % Fehler). Dafür wäre VoxLock nötig (Abschnitt 6).

## Nebenbefund: Parakeet-Download

Beim Laden des Erkennungsmodells für die Messung fiel auf: Im Hugging-Face-Repo `csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8` wurde `encoder.int8.onnx` am 2026-12-14 ersetzt. `main` liefert jetzt 653 312 901 B mit SHA-256 `269c3819…`; der Katalog in `model_manager.dart` erwartet 652 282 294 B mit `1afbe69c…`. [V] Die erwartete Datei liegt weiter im Commit `ed5d745623472f97cfc2e6c2916ee248798fc5a8`. Folge: Ein neuer Download in der App dürfte mit „Prüfsumme falsch“ enden. [A, aus dem Code geschlossen, nicht am Handy geprüft] Abhilfe außerhalb dieses Tasks: URL auf den Commit festlegen (`…/resolve/ed5d7456…/encoder.int8.onnx`) oder Größe und Prüfsumme nachziehen. Canary ist nicht betroffen.

## Quellen

- sherpa-onnx, Dart-Paket 2.0.3: `lib/src/offline_speech_denoiser.dart`, `offline_speech_denoiser_config.dart`, `online_speech_denoiser.dart` im Pub-Cache; https://pub.dev/packages/sherpa_onnx
- sherpa-onnx, Modelle: https://github.com/k2-fsa/sherpa-onnx/releases/tag/speech-enhancement-models
- sherpa-onnx, Doku Speech Enhancement: https://k2-fsa.github.io/sherpa/onnx/speech-enhancement/index.html , DPDFNet: https://k2-fsa.github.io/sherpa/onnx/speech-enhancement/dpdfnet.html , VoxLock: https://k2-fsa.github.io/sherpa/onnx/speech-enhancement/voxlock.html
- GTCRN (MIT): https://github.com/Xiaobin-Rong/gtcrn ; Rong u. a., ICASSP 2024, https://ieeexplore.ieee.org/document/10448310
- DPDFNet (Apache-2.0): https://github.com/ceva-ip/DPDFNet , https://huggingface.co/Ceva-IP/DPDFNet , https://arxiv.org/abs/2512.16420
- VoxLock (Apache-2.0): https://github.com/arbazsiddiqui/voxlock , https://huggingface.co/arbazsiddiqui/voxlock
- Chondhekar u. a., „When De-noising Hurts“: https://arxiv.org/abs/2512.17562
- SAM-Audio vor Whisper: https://arxiv.org/abs/2603.04710
- Iwamoto u. a., „How Bad Are Artifacts?“: https://arxiv.org/abs/2201.06685 ; Ochiai u. a.: https://arxiv.org/abs/2404.14860
- Erkennungsmodelle der Messung: https://huggingface.co/csukuangfj/sherpa-onnx-nemo-parakeet-tdt-0.6b-v3-int8 , https://huggingface.co/csukuangfj/sherpa-onnx-nemo-canary-180m-flash-en-es-de-fr-int8
