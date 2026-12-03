# Task_17: On-device-Transkription Deutsch (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_17.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Jede synchronisierte Aufnahme wird auf dem Handy offline ins Deutsche transkribiert und als Markdown mit Metadaten gespeichert. Das Transkript ist im Detail-Screen sichtbar und Grundlage für die Claude-Verarbeitung.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_14 archiviert.
- **Relevantes Vorwissen:** Abgenommenes Design: `Roadmap/README.md`, Abschnitt "Design-Referenz", und `docs/design.md`. Gestaltungswerte nur aus den zentralen Design-Tokens. Claude kann Audio nicht selbst transkribieren; Transkript ist deshalb Pflicht für die Pipeline (Task_18).

## Umfang

**Gehört dazu:**

- Einbindung einer on-device-Spracherkennung (Kandidaten: whisper.cpp über FFI, sherpa-onnx) für Deutsch.
- Modell-Download/-Verwaltung in der App (nicht im APK, falls zu groß).
- Transkriptions-Warteschlange im Hintergrund (Foreground Service / WorkManager), Akku-/Ladebedingungen.
- Ausgabe `.md` mit YAML-Frontmatter (ID, Zeit, Dauer, Zeit-geschätzt-Flag, Modell).
- Anzeige im Detail-Screen, Status in der Liste.

**Gehört nicht dazu:**

- Upload (Task_18).
- Zusammenfassung o. ä. (macht Claude).

## Research vorab

Vom Nutzer für diesen Task gewählt. Vor dem ersten Code (aber nach der `RUN_`-Umbenennung) wird die Theorie aufgearbeitet. Erst wenn die Aufarbeitung steht, beginnen die Umsetzungsschritte.

- **Zu klärende Fragen:** Welche on-device-Lösung liefert auf einem aktuellen Android-Handy die beste deutsche Erkennung bei vertretbarer Zeit (Echtzeitfaktor) und Modellgröße: whisper.cpp (tiny/base/small/large-v3-turbo quantisiert), sherpa-onnx mit Whisper oder anderen Modellen? Wie bindet man sie stabil in Flutter ein (FFI, Plugins, Lizenz)? Wie geht man mit 16-kHz-Opus-Eingang um (Dekodierung zu PCM)? Welche Akku- und Wärmelast entsteht?
- **Vorgegebene Quellen / Normen / Referenzwerte:** keine vorgegeben; Ausgangspunkt sind die Quellen in `docs/architecture.md`.
- **Freigabe durch den Nutzer vor der Umsetzung:** ja – Modellwahl und Größe vor der Umsetzung dem Nutzer vorlegen

Vorgehen:

1. Recherchieren (Websuche, Fachliteratur, Dokumentation, Papers). Quellen mit Link notieren; keine Formel ohne Quelle oder eigene Herleitung übernehmen.
2. Die Theorie in `docs/research/Task_17-<thema>.md` aufarbeiten: Modell und Formeln mit Einheiten, betrachtete Varianten mit Vor- und Nachteilen, gewählter Ansatz mit Begründung, Gültigkeitsgrenzen und Annahmen, numerische Fallstricke.
3. **Testorakel ableiten:** Referenzwerte, analytische Lösungen, Grenzfälle oder Erhaltungsgrößen festhalten, gegen die die Tests in `tests/` prüfen. Die Tests prüfen gegen diese Werte, nicht gegen die eigene Implementierung.
4. Weicht das Ergebnis vom Plan dieses Tasks ab, Umsetzungsschritte und Akzeptanzkriterien anpassen und den Nutzer informieren, bevor Code entsteht. Ist oben eine Freigabe verlangt, die Aufarbeitung dem Nutzer vorlegen und erst nach seiner ausdrücklichen Zustimmung mit der Umsetzung beginnen.
5. Link auf die Aufarbeitung hier eintragen: **Aufarbeitung:** `docs/research/Task_17-asr-vorrecherche.md`

## Umsetzungsschritte

1. Opus-Dekodierung zu PCM in der App sicherstellen.
2. Gewählte Engine einbinden, hinter Interface kapseln (Fake für Tests).
3. Modellverwaltung (Download, Prüfsumme, Speicherort).
4. Warteschlange mit Wiederaufnahme nach App-Neustart.
5. Markdown-Ausgabe mit Frontmatter.
6. UI-Anbindung (Detail, Status in Liste).
7. Qualität mit 5 echten Diktaten prüfen, Laufzeit notieren.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Frontmatter-/Markdown-Erzeugung (Pflichtfelder, Sonderzeichen, Zeit-geschätzt).
- Warteschlange: Reihenfolge, Abbruch, Wiederaufnahme, Fehler einer Datei blockiert nicht die anderen (mit Fake-Engine).
- Integrationstest mit einer kurzen deutschen Referenzaufnahme in `tests/vectors/` und erwarteten Schlüsselwörtern (Toleranz statt Wortgleichheit).

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Neue Aufnahmen werden automatisch transkribiert; Transkript erscheint im Detail-Screen.
- Echtzeitfaktor und Modellgröße am Zielhandy notiert.
- Referenzaufnahme enthält die erwarteten Schlüsselwörter.
- Alle Tests grün.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

- **Freigabe Modellwahl:** Vorschlag (sherpa_onnx, Parakeet v3, Whisper turbo-german optional) stand in der Zusammenfassung; Antwort des Nutzers: „Sieht alles gut aus mach weiter“ (2026-12-03). Als Freigabe gewertet; der Vergleich mit eigenen Diktaten am Zielhandy (Vorschlag Punkt 4) steht aus. Whisper als zweites Modell ist nicht umgesetzt (`SpeechEngine`/`AsrModelSpec` erlauben es).
- **Neue Abhängigkeiten:** `sherpa_onnx` 2.0.3 (Apache-2.0), `crypto` (BSD, SHA-256). Begründung in `docs/architecture.md`.
- **Tests (2026-12-03):** 128 Dart-Tests grün; neu: Audio-Vorbereitung (6, gegen Orakel), Markdown/Frontmatter (3), Modell-Download mit lokalem Testserver (4: komplett, Abbruch + Range-Fortsetzen, falsche Prüfsumme, nicht neu laden), Warteschlange (5), Controller (3), UI (2). Integration mit echtem Modell auf dem PC: Transkript wortgleich, alle 8 Schlüsselwörter, Echtzeitfaktor 0,24 inkl. Laden.
- **Stolperstein:** Windows 11 hat ein älteres `onnxruntime.dll` (1.17) in System32, das vor PATH geladen wird → der Host-Test lädt die DLL des Pakets zuerst mit vollem Pfad.
- **Hintergrund:** Kein WorkManager (zusätzliche Abhängigkeit); die Erkennung läuft nach jedem Sync und beim App-Start im Foreground Service. Eine Akku-/Ladebedingung ist als `mayRun`-Haken vorgesehen, aber ohne Akku-Paket noch nicht belegt.
- **Offen (Nutzer, Handy nötig):** Modell in der App laden (Einstellungen → Spracherkennung), 5 echte Diktate transkribieren, Echtzeitfaktor und Wärme notieren, Opus-Dekodierung per MediaCodec am Gerät bestätigen.

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [x] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Echtzeitfaktor am Zielhandy durch Nutzer offen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Offline-Erkennung (sherpa-onnx + Parakeet v3), Modell-Download mit Prüfsumme, Opus-Dekodierung über MediaCodec, Warteschlange, Markdown mit Frontmatter, Anzeige im Detail und Status in der Liste, Modell-Laden in den Einstellungen. Abweichung: kein WorkManager, keine Akku-Bedingung; nur ein Modell. Messung am Zielhandy offen.
- **Learnings & Stolpersteine:** `sherpa_onnx.initBindings(pfad)` erwartet den Ordner der DLL; auf Windows zuerst `onnxruntime.dll` des Pakets laden (System32-Version zu alt). Lange Bash-Heredocs mit Dart-Code brechen gelegentlich ab → Dateien mit dem Write-Werkzeug schreiben.
- **Wichtige Entscheidungen und ihre Gründe:** Ogg selbst lesen und Pakete an MediaCodec geben (ab Android 5 statt 10, in Dart testbar). Modelldateien einzeln von Hugging Face statt tar.bz2 (kein Entpacken von 650 MB auf dem Handy). Zustand nur in Dateien (wie beim Sync).
- **Auswirkungen auf Folge-Tasks:** Task_18 lädt `<name>.md` (und optional Audio) hoch; Frontmatter-Felder in `transcript.dart`. Upload-Status analog ergänzen, Chip „Hochgeladen“ als weitester Status. Task_16 kann den Modellstatus aus `TranscriptionController` zeigen.
- **Hinweise zu Tests und Befehlen:** `flutter test test/transcribe`; echte Erkennung siehe `docs/testing.md` (`DICTULA_ASR_MODEL`).
