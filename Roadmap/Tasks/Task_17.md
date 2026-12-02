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

<!-- RESEARCH-OFFEN: Nach Abschluss der Aufarbeitung Link eintragen und diese Zeile löschen. -->

- **Zu klärende Fragen:** Welche on-device-Lösung liefert auf einem aktuellen Android-Handy die beste deutsche Erkennung bei vertretbarer Zeit (Echtzeitfaktor) und Modellgröße: whisper.cpp (tiny/base/small/large-v3-turbo quantisiert), sherpa-onnx mit Whisper oder anderen Modellen? Wie bindet man sie stabil in Flutter ein (FFI, Plugins, Lizenz)? Wie geht man mit 16-kHz-Opus-Eingang um (Dekodierung zu PCM)? Welche Akku- und Wärmelast entsteht?
- **Vorgegebene Quellen / Normen / Referenzwerte:** keine vorgegeben; Ausgangspunkt sind die Quellen in `docs/architecture.md`.
- **Freigabe durch den Nutzer vor der Umsetzung:** ja – Modellwahl und Größe vor der Umsetzung dem Nutzer vorlegen

Vorgehen:

1. Recherchieren (Websuche, Fachliteratur, Dokumentation, Papers). Quellen mit Link notieren; keine Formel ohne Quelle oder eigene Herleitung übernehmen.
2. Die Theorie in `docs/research/Task_17-<thema>.md` aufarbeiten: Modell und Formeln mit Einheiten, betrachtete Varianten mit Vor- und Nachteilen, gewählter Ansatz mit Begründung, Gültigkeitsgrenzen und Annahmen, numerische Fallstricke.
3. **Testorakel ableiten:** Referenzwerte, analytische Lösungen, Grenzfälle oder Erhaltungsgrößen festhalten, gegen die die Tests in `tests/` prüfen. Die Tests prüfen gegen diese Werte, nicht gegen die eigene Implementierung.
4. Weicht das Ergebnis vom Plan dieses Tasks ab, Umsetzungsschritte und Akzeptanzkriterien anpassen und den Nutzer informieren, bevor Code entsteht. Ist oben eine Freigabe verlangt, die Aufarbeitung dem Nutzer vorlegen und erst nach seiner ausdrücklichen Zustimmung mit der Umsetzung beginnen.
5. Link auf die Aufarbeitung hier eintragen: **Aufarbeitung:** `docs/research/…`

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
