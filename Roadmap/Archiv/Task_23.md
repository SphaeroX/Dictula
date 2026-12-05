# Task_23: KI-Assistent: automatischer Titel und Ordner-Sortierung (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_23.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Nach der Transkription bekommt jede Aufnahme lokal auf dem Handy einen kurzen Titel und – falls Auto-Sortieren aktiv ist – einen Ordner aus den vorhandenen Ordnern des Nutzers.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_21 und Task_22 archiviert.
- **Relevantes Vorwissen:** Vorrecherche `docs/research/Task_22-23-vorrecherche-modelle.md` (Favorit: `flutter_edge_ai` + Gemma 4 E2B `.litertlm`, JSON-Schema mit Ordner-Enum). Neue Abhängigkeit → Begründung in `docs/architecture.md`.

## Umfang

**Gehört dazu:**

- `TextAssistant`-Interface (Fake für Tests) mit `suggest(transcript, folders) → {title, folder}`.
- Einbindung der gewählten Laufzeit, Modell-Download in den Einstellungen (wie ASR).
- Schritt in der Pipeline nach der Transkription, vor dem Upload; Titel und Ordner im Frontmatter.
- Einstellungen: Auto-Titel, Auto-Sortieren; manuelle Änderung wird nie überschrieben.

**Gehört nicht dazu:**

- Zusammenfassungen (macht die Claude-Routine).

## Research vorab

Ausgangspunkt ist die Vorrecherche `docs/research/Task_22-23-vorrecherche-modelle.md`. Vor dem ersten Code (aber nach der `RUN_`-Umbenennung) die dort als „unverifiziert“ markierten Werte mit Primärquellen prüfen.

- **Zu klärende Fragen:** Welche Laufzeit (`flutter_edge_ai` mit LiteRT-LM vs. llama.cpp) und welches Gemma-Modell (Gemma 4 E2B, Gemma 3 1B) liefern auf dem Handy des Nutzers brauchbare deutsche Titel und eine zuverlässige Ordnerwahl? minSdk 30 und arm64-only akzeptabel? Gated Download/Token nötig? RAM und Zeit pro Notiz? Prompt und JSON-Schema; Testorakel (feste Beispieltranskripte mit erwarteten Ordnern).
- **Freigabe durch den Nutzer vor der Umsetzung:** ja – Modellliste, Größen und Lizenzen vorlegen

Vorgehen wie in `Roadmap/AGENTS.md`, Abschnitt 3, Punkt 4: aufarbeiten in `docs/research/Task_23-<thema>.md`, Testorakel ableiten, Link hier eintragen: **Aufarbeitung:** `docs/research/Task_23-ki-assistent.md`

## Umsetzungsschritte

1. Research vorab, Freigabe.
2. Tests mit Fake-Assistent für Pipeline, Persistenz, „manuell schlägt automatisch“; dann umsetzen.
3. Laufzeit einbinden, Parser für die JSON-Antwort mit Fallback (ungültiger Ordner → Unsortiert).
4. Am Handy prüfen (Nutzer), Zeit pro Notiz notieren.
5. Doku.

## Tests

- Parser: gültige/ungültige JSON-Antwort, unbekannter Ordner, zu langer Titel.
- Pipeline-Reihenfolge Transkription → Assistent → Upload, Fehler blockiert den Upload nicht.

## Akzeptanzkriterien

- Titel und Ordner erscheinen automatisch nach der Transkription (Fake-Tests), am Handy durch Nutzer bestätigt.
- Alle Tests grün.

## Offene Fragen / Annahmen

- Erledigt: Der Nutzer hat am 2026-12-05 geschrieben: „Also muss jetzt kein Gemma-Model von Google sein, sondern halt Models, die sich dazu eignen …“. Gewählt wurde Qwen3.5 (1,3 bzw. 0,5 GB).

## Notizen zu diesem Task

- **Freigabe:** Der Nutzer hat geschrieben „Machen wir soweit alles fertig …“ (2026-12-05). Hinweis des Nutzers: Pixel 11 mit TPU. Ein NPU-Modell (Gemma 4 E2B Tensor G6) ist als Folgearbeit vorgesehen.
- **Neue Abhängigkeit:** `llamadart` ^0.25.1 (MIT). Begründung in `docs/architecture.md` und in der Aufarbeitung.
- **Tests:** 11 Assistent-Tests, 1 Upload-Zurückhalten, 1 Einstellungs-Screen, 1 Katalog-Schlüssel, dazu die Integration mit beiden echten Modellen (je 3 von 4). Insgesamt 238 grün.

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [x] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** llamadart statt flutter_edge_ai und Qwen3.5 statt Gemma (Begründung in der Aufarbeitung). Titel im Detail-Screen noch nicht editierbar, ein manueller Titel ist vorbereitet (`LibraryController.setTitle`). Der Ordner-Status „Wird sortiert …“ hat keinen eigenen Chip.
- **Learnings & Stolpersteine:** llamadart lädt die Native-Laufzeit auch für `flutter test` unter Linux, Integrationstests mit echtem Modell gehen also auf dem Host. In Widget-Tests liegt Inhalt unterhalb des 600-px-Fensters: vor `tap` `ensureVisible` aufrufen.
- **Wichtige Entscheidungen und ihre Gründe:**
- **Auswirkungen auf Folge-Tasks:** Task_24 (Sync per Knopf bei geschlossener App) stößt dieselbe Kette an: Sync, Transkription, Assistent, Upload.
- **Hinweise zu Tests und Befehlen:**
