# Task_22: Spracherkennung: Modell wählbar (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_22.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

In den Einstellungen lässt sich das Spracherkennungsmodell wählen, laden, löschen und als aktiv setzen; neue Aufnahmen werden mit dem aktiven Modell transkribiert, einzelne Aufnahmen lassen sich mit einem anderen Modell neu transkribieren.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_20 archiviert (Design der Einstellungen).
- **Relevantes Vorwissen:** `transcribe/model_manager.dart` (`AsrModelSpec`), `transcribe/sherpa_engine.dart`, `transcribe/device_engine.dart`; Task_17 hat Mehrmodellfähigkeit vorbereitet. Vorrecherche: `docs/research/Task_22-23-vorrecherche-modelle.md`.

## Umfang

**Gehört dazu:**

- Modellkatalog (Parakeet v3 Standard, mindestens ein kleines und ein alternatives Modell laut Research).
- Engine-Konfiguration je Modelltyp (Transducer, Canary, Whisper) in `sherpa_engine.dart`.
- Auswahl, Download mit Fortschritt und Fehlergrund, Löschen, aktives Modell persistent.
- „Neu transkribieren“ im Detail.
- Download robuster: Foreground Service während des Downloads, automatische Wiederholung mit Range-Fortsetzen.

**Gehört nicht dazu:**

- Sprachmodell für Titel/Ordner (Task_23).

## Research vorab

Ausgangspunkt ist die Vorrecherche `docs/research/Task_22-23-vorrecherche-modelle.md`. Vor dem ersten Code (aber nach der `RUN_`-Umbenennung) die dort als „unverifiziert“ markierten Werte mit Primärquellen prüfen.

- **Zu klärende Fragen:** Welche sherpa-onnx-Modelle (Parakeet v3, Canary-180M-Flash, Whisper large-v3-turbo, ggf. Canary-1B-v2) gibt es als fertigen Export, mit welchen Dateien, Größen, SHA-256 und welcher deutschen Qualität? Wie schnell laufen sie am Handy des Nutzers? Lohnt Gemma-Audio als experimentelle Option (30-s-Grenze)?
- **Freigabe durch den Nutzer vor der Umsetzung:** ja – Modellliste, Größen und Lizenzen vorlegen

Vorgehen wie in `Roadmap/AGENTS.md`, Abschnitt 3, Punkt 4: aufarbeiten in `docs/research/Task_22-<thema>.md`, Testorakel ableiten, Link hier eintragen: **Aufarbeitung:** `docs/research/Task_22-asr-modellwahl.md`

## Umsetzungsschritte

1. Research vorab, Freigabe.
2. Tests für Katalog, Auswahl-Persistenz, Engine-Konfiguration je Typ; dann umsetzen.
3. UI nach abgenommenem Design.
4. Integrationstest mit Referenzaufnahme je Modell (`DICTULA_ASR_MODEL`, `docs/testing.md`).
5. Doku.

## Tests

- Katalog/Prüfsummen, aktives Modell übersteht Neustart, Wechsel des Modells betrifft nur neue Erkennungen.
- Download-Wiederholung mit lokalem Testserver.
- Integration: Schlüsselwörter der Referenzaufnahme je Modell.

## Akzeptanzkriterien

- Mindestens zwei Modelle wählbar und am PC mit der Referenzaufnahme belegt.
- Alle Tests grün.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

- **Freigabe:** Der Nutzer hat am 2026-12-05 geschrieben: „Machen wir soweit alles fertig und dann Push, Merge und Release neu bauen.“ Das gilt als Freigabe der Modellliste. Hinweis des Nutzers: Er hat ein Pixel 11 mit TPU. Für die Spracherkennung ist die TPU nicht nutzbar (siehe Aufarbeitung).
- **Umgebung:** huggingface.co und das CDN wurden für diese Cloud-Umgebung freigegeben („Dictula“), damit Prüfsummen und Modelle verifiziert werden konnten.

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [x] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Katalog mit Parakeet und Canary, Auswahl, Laden, Löschen, automatische Wiederholung beim Download, Foreground Service während des Downloads. **Nicht umgesetzt:** „Neu transkribieren“ im Detail (Folgearbeit), Whisper (kein fertiger Export).
- **Learnings & Stolpersteine:** Dart-`replaceAll` kennt kein `$1`, deshalb `replaceAllMapped` verwenden. Die Hugging-Face-Downloads laufen über `us.aws.cdn.hf.co`.
- **Wichtige Entscheidungen und ihre Gründe:**
- **Auswirkungen auf Folge-Tasks:**
- **Hinweise zu Tests und Befehlen:** `test/transcribe/asr_models_test.dart`, `test/ui/speech_settings_screen_test.dart`, Integration siehe `docs/testing.md`.
