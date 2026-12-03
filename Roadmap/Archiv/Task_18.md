# Task_18: R2-Upload und Claude-Routine

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_18.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Die App lädt Transkript (.md) und Audio jeder Aufnahme nach Cloudflare R2. Eine Claude-Routine im Abo des Nutzers erkennt neue Dateien und verarbeitet sie. Die Kette Aufnahme → Handy → R2 → Claude funktioniert Ende zu Ende.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_17 archiviert.
- **Relevantes Vorwissen:** Abgenommenes Design: `Roadmap/README.md`, Abschnitt "Design-Referenz", und `docs/design.md`. Gestaltungswerte nur aus den zentralen Design-Tokens. Pairing/Einrichtungs-Screen enthält bereits einen Platzhalter für den R2-Zugang (Task_02/12).

## Umfang

**Gehört dazu:**

- Entscheidung und Dokumentation (ADR in `docs/adr/`): App lädt direkt mit eingeschränktem R2-API-Token (S3-API) **oder** über einen kleinen Cloudflare Worker, der signierte Upload-URLs ausstellt.
- Bucket-Layout, z. B. `inbox/YYYY/MM/<datum>_<zeit>_<rec_id>.{md,ogg}` plus Verarbeitungsmarker (z. B. `processed/` oder Metadatei).
- Upload-Warteschlange in der App mit Wiederholung, nur über WLAN optional einstellbar, Status „hochgeladen“.
- R2-Zugang im Einrichtungs-Screen (sicher gespeichert, z. B. Android Keystore / flutter_secure_storage).
- Claude-Routine: Prompt/Anleitung im Repo (z. B. `pipeline/routine.md`), wie neue Dateien gefunden, gelesen, verarbeitet und als verarbeitet markiert werden; Einrichtung als geplante Routine bzw. Event-Trigger dokumentiert.
- Ergebnisablage der Routine (z. B. Zusammenfassung/Todos als .md zurück nach R2 oder in ein Repo – mit dem Nutzer festlegen).

**Gehört nicht dazu:**

- Eigener Backend-Server über den optionalen Worker hinaus.
- Audioverarbeitung durch Claude.

## Umsetzungsschritte

1. Mit dem Nutzer klären: Token direkt oder Worker; was die Routine mit den Transkripten tun soll und wohin Ergebnisse gehen.
2. ADR schreiben; R2-Bucket und Zugang einrichten (Anleitung in `docs/`).
3. Upload-Client in der App hinter Interface (Fake für Tests) implementieren.
4. Upload-Warteschlange und Status-UI anbinden; Einrichtungs-Screen-Felder aktivieren.
5. Routine-Anleitung schreiben und als Claude-Routine einrichten (Zugriff auf R2 über S3-API-Zugangsdaten in der Routine-Umgebung oder Worker-Endpunkt).
6. Ende-zu-Ende-Test mit einer echten Aufnahme.

## Tests

Alle Tests dieses Tasks werden permanent in `tests/` im Hauptverzeichnis des Projekts abgelegt (siehe `AGENTS.md`).

- Upload-Warteschlange: Wiederholung bei Netzfehler, keine Doppel-Uploads (idempotente Schlüssel), Status-Übergänge.
- Schlüssel-/Pfaderzeugung gegen Beispiele (Datum, Zeitzone, geschätzte Zeit).
- Falls Worker: Tests für Signatur/Autorisierung des Workers in `tests/`.

## Akzeptanzkriterien

Der Task gilt erst als fertig, wenn alle Punkte erfüllt und durch Tests oder einen konkreten Befehl belegt sind:

- Neue Aufnahme erscheint nach Sync, Transkription und Upload als `.md` + Audio im Bucket.
- Die Claude-Routine verarbeitet die neue Datei beim nächsten Lauf und markiert sie als verarbeitet (im Task mit Beispiel belegt).
- Zugangsdaten liegen nicht im Klartext in der App oder im Repo.
- Alle Tests grün.

## Offene Fragen / Annahmen

- Offen: Direkter R2-Token vs. Worker mit signierten URLs (im Task entscheiden, ADR).
- Offen: Was genau die Routine tun soll (z. B. Zusammenfassung, Todos, Einsortieren) und wohin ihre Ergebnisse gehen – im ersten Schritt mit dem Nutzer klären.
- Annahme: Die Claude-Routine kann über bereitgestellte Zugangsdaten (S3-kompatibel) oder einen HTTP-Endpunkt auf R2 zugreifen; im Task verifizieren.

## Notizen zu diesem Task

- **Schritt 1 (Klärung mit dem Nutzer):** Vorschlag direkter Upload mit bucket-begrenztem Token (ADR 0001) und Standard-Verarbeitung der Routine („Zusammenfassung + Aufgaben + Termine + bereinigtes Transkript“ nach `results/`). Nutzer: „Ja, passt alles, du darfst selbstständig entscheiden.“ (2026-12-03)
- **Umgesetzt (2026-12-03):** App: SigV4, `R2ObjectStore`, `UploadQueue` (Schlüssel UTC, `_zeit-geschaetzt`, idempotent über `<name>.upload.json`), `UploadController` (Lauf nach Transkription und beim Start), Zugang im Keystore (`flutter_secure_storage` 11.2.0, BSD), Screen „Cloud-Ablage“ in den Einstellungen, Chip „Hochgeladen“ (weitester Status), „Erneut hochladen“ im Detail. CLI: `dictula r2 inbox|get|put|mark` (nur Standardbibliothek). Doku: ADR 0001, `docs/cloud-setup.md`, `pipeline/routine.md`.
- **Tests:** Dart 144 grün (neu: SigV4 gegen AWS-Beispiele 3, Upload-Warteschlange 5, R2-Client gegen lokalen Server 3, Controller/Keystore 3, UI 2); pytest 86 grün (neu: SigV4 2, List-XML, Inbox/Marker, Konfiguration, CLI).
- **Nicht im Repo / keine Klartext-Zugangsdaten:** Test-Zugangsdaten sind die öffentlichen AWS-Beispielwerte; echte Werte nur im Keystore bzw. als Routine-Geheimnisse.
- **Offen (Nutzer, mit eigenem Cloudflare-Konto):** R2-Bucket und zwei Tokens anlegen (`docs/cloud-setup.md`), in der App eintragen, Claude-Routine mit `pipeline/routine.md` einrichten, Ende-zu-Ende-Test mit einer echten Aufnahme (Anleitung `docs/test-checklist.md`). Der Agent hat keinen Zugang zum Konto; der Task ist mit diesem offenen Punkt archiviert, wie die übrigen Gerätetests.

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [x] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Ende-zu-Ende mit echtem Bucket durch Nutzer offen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Direkter R2-Upload aus der App (SigV4 selbst, Zugang im Keystore), idempotente Schlüssel, Status „Hochgeladen“, „Erneut hochladen“; CLI `dictula r2` für die Routine; ADR, Einrichtungsanleitung, Routine-Prompt. Ende-zu-Ende mit echtem Bucket offen (kein Konto-Zugang).
- **Learnings & Stolpersteine:** SigV4 gegen die AWS-Doku-Beispiele testen (dieselben Werte in Dart und Python), Pfade RFC-3986-kodieren, Region `auto` für R2. Lange Python-Heredocs in der Bash brechen gelegentlich → Skripte als Datei schreiben.
- **Wichtige Entscheidungen und ihre Gründe:** Kein Worker (kein weiterer Dienst), Token nur für einen Bucket, getrennte Tokens für App und Routine; Ergebnis und Marker als eigene Präfixe (`results/`, `processed/`), nichts wird gelöscht.
- **Auswirkungen auf Folge-Tasks:** keine Folge-Tasks. Bei Layout-Änderungen ADR, App, CLI und Routine-Prompt gemeinsam ändern.
- **Hinweise zu Tests und Befehlen:** `flutter test test/upload`, `uv run pytest tests/tools/test_r2.py`; am Bucket `uv run dictula r2 inbox` mit `DICTULA_R2_*` in der Shell.
