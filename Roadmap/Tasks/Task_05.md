# Task_05: I2S-Capture, DSP und CLI `dump-pcm`

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_05.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Beide Mikrofone werden über I2S eingelesen, zu mono gemischt und aufbereitet; über USB lässt sich ein Mitschnitt als WAV auf den PC holen. Damit ist die Audioqualität früh hörbar und prüfbar.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_04 archiviert.
- **Relevantes Vorwissen:** ICS-43434 (U4 links, LR=GND; U5 rechts, LR=3V3), SCK=GPIO2, WS=GPIO3, SD=GPIO4. Ziel-Samplerate 16 kHz. `docs/architecture.md`, Abschnitt Audio-DSP.

## Umfang

**Gehört dazu:**

- I2S-Treiber stereo, 16 kHz, 24-Bit-Samples aus 32-Bit-Slots; DMA in einen PCM-Ringbuffer.
- DSP in `dictula_core/audio_dsp`: (L+R)/2, Hochpass ~100 Hz, feste Verstärkung, Soft-Limiter, Ausgabe 16-Bit mono.
- Verwerfen der ersten ~100 ms nach Mic-Start (Einschwingen).
- Debug-Modus Stereo-Rohdaten.
- Python-CLI `tools/dictula_cli` (Paketgerüst) mit Befehl `dump-pcm`: startet Mitschnitt per Button oder Befehl über USB-CDC und schreibt WAV.
- Drop-Zähler (verlorene Blöcke) im Log.

**Gehört nicht dazu:**

- Kompression und Flash-Speicherung (Task_06/07).
- Endgültiges Sync-Protokoll (Task_08) – hier reicht ein einfacher Debug-Stream.

## Umsetzungsschritte

1. I2S-HAL für den C3 implementieren und Mic-Start/Stopp kapseln.
2. DSP-Kette im Kern implementieren (Integer/Fixed-Point, keine Floats im Hot-Path).
3. Einfachen USB-CDC-Debugstream für PCM bauen.
4. `tools/dictula_cli` als Python-Paket anlegen, `dump-pcm` implementieren.
5. Aufnehmen, anhören, L/R-Zuordnung im Stereo-Debugmodus prüfen (links/rechts antippen).
6. Pegel und Grundrauschen messen und Verstärkung festlegen; Werte in `docs/` dokumentieren.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Host-Tests der DSP: Mix korrekt, Hochpass dämpft DC/50 Hz und lässt 1 kHz passieren (gegen erwartete Amplituden), Limiter begrenzt ohne Überlauf, Sättigung an Int-Grenzen.
- pytest in `tests/tools/` für WAV-Schreiben und Stream-Parsing des CLI (mit aufgezeichneten Beispieldaten).

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- `dictula dump-pcm` erzeugt eine abspielbare 16-kHz-Mono-WAV; Sprache ist klar verständlich (Nutzer bestätigt).
- Drop-Zähler bleibt bei 60 s Mitschnitt bei 0.
- DSP- und CLI-Tests grün.

## Offene Fragen / Annahmen

- Ob der ICS-43434 bei 16 kHz (SCK ~1 MHz) im Low-Power-Modus läuft, im Datenblatt prüfen und notieren (relevant für Task_09).

## Notizen zu diesem Task

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [ ] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [ ] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [ ] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [ ] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [ ] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

<!-- ERKENNTNISSE-OFFEN: Vor der Archivierung ausfüllen und diese Zeile löschen. -->

Vor der Archivierung vom Agenten auszufüllen. Schreibe so, dass ein Agent, der diesen Task nie gesehen hat, davon bei späteren Tasks profitiert:

- **Umgesetzt (und Abweichungen vom Plan):**
- **Learnings & Stolpersteine:**
- **Wichtige Entscheidungen und ihre Gründe:**
- **Auswirkungen auf Folge-Tasks:**
- **Hinweise zu Tests und Befehlen:**
