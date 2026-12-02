# Task_07: Opus-Encoder und Aufnahme-Pipeline (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_07.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Button halten nimmt tatsächlich auf: Audio läuft von den Mics über DSP und Opus-Encoder (16 kbps) in den Log-Ring. Der Echtzeitfaktor auf dem C3 ist gemessen; ADPCM steht als Fallback bereit.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_05 und Task_06 archiviert.
- **Relevantes Vorwissen:** `docs/architecture.md`, Abschnitte Codec und Speicher. Puffer: PCM-Ring ~16 KB → Encoder-Task → Encoded-Ring ~8 KB → Writer-Task. Pre-Roll ab ARMED (Task_04-FSM).

## Umfang

**Gehört dazu:**

- Opus-Encoder (SILK, 16 kHz mono, 16 kbps, 20-ms-Frames, Complexity 0, Fixed-Point) als IDF-Komponente eingebunden.
- IMA-ADPCM-Encoder als Fallback, wählbar über Konfiguration; Codec-ID im Sektor-Header.
- Task-Pipeline Capture → Encode → Write mit Ringpuffern und Drop-Zählern.
- Pre-Roll: Mics starten bei ARMED, Audio ab Tastendruck landet in der Aufnahme.
- Anbindung an die FSM: Start/Stopp/Verwerfen, LED „Speicher voll“.
- CLI-Befehl `bench` oder Log-Ausgabe für Echtzeitfaktor und CPU-Last.

**Gehört nicht dazu:**

- Übertragung zum PC (Task_08).
- Energiesparen (Task_09).

## Research vorab

Vom Nutzer für diesen Task gewählt. Vor dem ersten Code (aber nach der `RUN_`-Umbenennung) wird die Theorie aufgearbeitet. Erst wenn die Aufarbeitung steht, beginnen die Umsetzungsschritte.

- **Zu klärende Fragen:** Welche Opus-Implementierung eignet sich für den ESP32-C3 (RV32IMC, 160 MHz, ohne FPU): `esphome/micro-opus`, `espressif/esp_audio_codec`, libopus mit FIXED_POINT? Welcher Echtzeitfaktor, RAM- und Stack-Bedarf ist zu erwarten? Welche Encoder-Einstellungen (Bitrate, Complexity, VBR/CBR, DTX) sind für Sprache bei 16 kHz optimal? Wie wird Opus später ohne Verlust in Ogg-Opus-Container verpackt (Pre-Skip, Granule-Positionen)? Wie ist IMA-ADPCM korrekt zu implementieren (Referenz-Testvektoren)?
- **Vorgegebene Quellen / Normen / Referenzwerte:** keine vorgegeben; Ausgangspunkt sind die Quellen in `docs/architecture.md`.
- **Freigabe durch den Nutzer vor der Umsetzung:** nein – nur informieren, wenn das Ergebnis vom Plan dieses Tasks abweicht

Vorgehen:

1. Recherchieren (Websuche, Fachliteratur, Dokumentation, Papers). Quellen mit Link notieren; keine Formel ohne Quelle oder eigene Herleitung übernehmen.
2. Die Theorie in `docs/research/Task_07-<thema>.md` aufarbeiten: Modell und Formeln mit Einheiten, betrachtete Varianten mit Vor- und Nachteilen, gewählter Ansatz mit Begründung, Gültigkeitsgrenzen und Annahmen, numerische Fallstricke.
3. **Testorakel ableiten:** Referenzwerte, analytische Lösungen, Grenzfälle oder Erhaltungsgrößen festhalten, gegen die die Tests in `tests/` prüfen. Die Tests prüfen gegen diese Werte, nicht gegen die eigene Implementierung.
4. Weicht das Ergebnis vom Plan dieses Tasks ab, Umsetzungsschritte und Akzeptanzkriterien anpassen und den Nutzer informieren, bevor Code entsteht. Ist oben eine Freigabe verlangt, die Aufarbeitung dem Nutzer vorlegen und erst nach seiner ausdrücklichen Zustimmung mit der Umsetzung beginnen.
5. Link auf die Aufarbeitung hier eintragen: **Aufarbeitung:** `docs/research/Task_07-opus-adpcm.md`

## Umsetzungsschritte

1. Encoder-Komponente einbinden und isoliert auf dem Gerät benchmarken (Echtzeitfaktor, Heap, Stack).
2. Entscheidung dokumentieren: Opus Default, wenn Echtzeitfaktor ≥ 1,5, sonst ADPCM Default.
3. ADPCM-Encoder im Kern implementieren (host-testbar).
4. Pipeline-Tasks und Puffer aufbauen, Drop-Zähler.
5. Pre-Roll und FSM-Anbindung implementieren.
6. Langzeittest: 10 Aufnahmen à 1–5 min, danach Flash-Inhalt prüfen.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Host-Test ADPCM gegen Referenz-Testvektoren aus dem Research.
- Host-Test der Frame-Verpackung `[len16][payload]` im Ring inkl. Grenzfall Frame über Sektorgrenze.
- Host-Test, dass Opus-Frames aus dem Ring wieder vollständig und in Reihenfolge gelesen werden (mit gespeicherten Beispiel-Frames).

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Echtzeitfaktor des gewählten Codecs auf dem Gerät gemessen und im Task notiert (Gate ≥ 1,5 für Opus).
- Drop-Zähler 0 bei 5-min-Aufnahme.
- Gedrückt halten → Aufnahme landet im Ring; < 1 s → verworfen; Speicher voll → Muster und keine Aufnahme.
- Alle Host-Tests grün.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

- Research: keine Abweichung vom Plan. micro-opus gewählt (offener Quelltext); `esp_audio_codec` bleibt Reserve.
- **Echtzeitfaktor am Gerät (2026-12-02):** Opus cx0 16 kbps **2,59** (Ø 7,7 ms, max 9,4 ms pro 20-ms-Frame, 15 KB Heap, ~21 KB Stack, Pre-Skip 312) → Gate ≥ 1,5 erfüllt, Opus ist Default. ADPCM: 147× Echtzeit.
- **Drop-Zähler bei 5-min-Aufnahme:** `REC 300` → 15 058 Frames (301,2 s), i2s=0 pcm=0 pkt=0.
- **Langzeittest:** 10 Aufnahmen (300/60/45/30/90/20/75/40/120/15 s) ohne Drops; `DLOGSTAT` danach: alle 15 Aufnahmen auf dem Gerät vollständig lesbar.
- **Speicher voll:** Flash per `DLOGFILL` gefüllt → `REC 5` meldet „Speicher voll“, LED-Muster, nichts geschrieben; nach `DLOGWIPE` wieder Aufnahme (mit Inline-Erase).
- **< 1 s verworfen / echtes Halten am Button:** Logik per FSM-Host-Tests und `recorder_discard()` abgedeckt; das physische Halten des Buttons konnte der Agent nicht ausführen (Nutzer abwesend) – `REC <s>` simuliert Druck, Haltezeit und Loslassen im Recorder. Manueller Test steht aus.
- Die Host-Tests „Frame-Verpackung über Sektorgrenze“ und „Frames vollständig und in Reihenfolge“ decken `test_dlog.c` (`test_sector_capacity_with_max_frames`, `test_multi_chunk_and_remount` mit variabler Paketgröße 20–80 B wie Opus) ab; echte Opus-Pakete prüft Task_08 über `pull`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** `dictula_core/adpcm` (bit-exakt gegen `audioop`), `main/codec.c` (Opus über micro-opus, ADPCM, `BENCH`), `main/recorder.c` (Capture → Encoder → Writer mit Pre-Roll, Speicher voll, Drop-Zählern), NVS für `boot_id` und rec_id-Untergrenze, Befehle `REC <s>` und `DLOGWIPE`. Physischer Buttontest steht aus.
- **Learnings & Stolpersteine:** micro-opus' nicht-threadsicherer Pseudostack stürzte beim ersten Encode ab → `CONFIG_OPUS_USE_ALLOCA` + 40 KB Task-Stack. Soft-Float (`sinf`) ist auf dem C3 sehr langsam; lange Rechenschleifen ohne `vTaskDelay` lösen den Task-Watchdog aus. Direkt nach dem Flashen braucht der USB-Port einige Sekunden, bevor `dictula console` Befehle annimmt.
- **Wichtige Entscheidungen und ihre Gründe:** Opus VBR cx0 (gemessen 2,59× Echtzeit). Pakete während ARMED bleiben im 16-KB-Ring; erst RECORD_START öffnet die Aufnahme im Flash (Kurzklicks verschleißen keinen Flash). `rtc_ms` im Header = Druckzeitpunkt. LED-Wünsche aus anderen Tasks laufen über eine Queue in die Hauptschleife.
- **Auswirkungen auf Folge-Tasks:** Task_08: LIST braucht `preskip` (= `codec_preskip_48k()`, 312) und `codec`; Ogg-Verpackung im CLI. `rec_id`s können Lücken haben (fehlgeschlagenes Öffnen). Die Kommandozeile in `pcm_dump.c` ist der Einstieg für den Protokoll-Parser (USB-Treiber dort installiert). Task_09: Writer-Task und Leerlauf-Pflege (`storage_maintain` ~1 Sektor/s) müssen mit Light Sleep zusammenspielen; Mics/I2S nur zwischen ARM und Ende aktiv. Task_16/CONFIG: Codec-Umschaltung über `codec_init()`.
- **Hinweise zu Tests und Befehlen:** `ctest -R adpcm`, Gerät: `REC <s>`, `BENCH 250 o|a`, `DLOGSTAT`, `DLOGWIPE` (siehe `docs/testing.md`).
