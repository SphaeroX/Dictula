# Task_26: Notiz aus mehreren Aufnahme-Segmenten, Abschluss per Kurzklick (Research)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt.
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_26.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendein Code geschrieben** wird.

## Ziel

Eine Notiz kann aus mehreren Haltevorgängen bestehen. Jedes Halten hängt ein Segment an die offene Notiz an. Ein Kurzklick schließt die Notiz ab. Nach einer einstellbaren Zeit ohne Aktivität schließt sie sich auch von selbst. Erst abgeschlossene Notizen werden synchronisiert, transkribiert und hochgeladen, als eine Datei bzw. ein Transkript.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_24 archiviert (Reihenfolge laut `Roadmap/AGENTS.md`). Task_25 ist reine Hardware-Doku und hängt nicht damit zusammen.
- **Nutzerwunsch (2026-12-05):** „… dass immer, wenn ich draufdrücke und eine Aufnahme starte, das eine Aufnahme ist und dann vielleicht noch ein Button-Shortcut, dass ich diese Aufnahme beenden kann, also dass die Datei dann abgeschlossen ist.“ Die Bedienung unten ist mit dem Nutzer abgestimmt (Vorschlag Kurzklick + Zeitfenster, Antwort „Ja, Task anlegen“).
- **Stand heute:** Jedes Halten ≥ Haltezeit erzeugt eine eigene Aufnahme (`dictula_core/button_fsm`, Tabellen in `docs/architecture.md`, Abschnitt „Bedienung und LED-Muster“). Kurzklick = Status-Muster + 60 s BLE-Advertising. Dreifachklick = Pairing.
- **Betroffen:** Firmware (`button_fsm`, Aufnahme-Pipeline, `dlog`), `docs/flash-format.md`, `docs/protocol.md`, `tests/vectors/`, CLI (`dictula pull`), App (Sync, Liste, Transkription, Upload), `docs/architecture.md`.

## Bedienung (abgestimmt)

| Geste / Ereignis | Wirkung |
|---|---|
| Halten ≥ Haltezeit, keine Notiz offen | neue Notiz, erstes Segment |
| Halten ≥ Haltezeit, Notiz offen | neues Segment derselben Notiz |
| Kurzklick | offene Notiz abschließen, dazu wie bisher Status-Muster und 60 s Advertising |
| Dreifachklick | Pairing (unverändert); schließt eine offene Notiz ebenfalls ab, weil der erste Klick ein Kurzklick ist |
| keine Aufnahme für N min (Standard 10, App: z. B. 1–60) | automatisch abschließen |
| USB angesteckt, Neustart/Brownout, Speicher fast voll, OTA | automatisch abschließen |

LED: Nach dem Loslassen bei weiter offener Notiz ein kurzes Muster „Segment gespeichert“ (neu, z. B. grün 60 ms). Beim Abschließen das bestehende „Gespeichert“ (grün 300 ms). Neue Muster bleiben unter 10 % Einschaltdauer.

## Umfang

**Gehört dazu:**

- Firmware: Notizzustand (offen/geschlossen, `note_id`, Segmentnummer, Zeitpunkt der letzten Aktivität), Abschluss-Ereignisse wie in der Tabelle, Zeitfenster als Einstellung in NVS (über das Protokoll setzbar).
- Flash-Format: Segmente bleiben eigene `dlog`-Aufnahmen (robust bei Stromausfall). Dazu kommen `note_id`, `segment_index` und ein Abschluss-Kennzeichen „letztes Segment“ (Header oder separater Abschluss-Eintrag; Research entscheidet). Spezifikation in `docs/flash-format.md`.
- Protokoll: Notiz-ID, Segmentnummer und Abschlussstatus in der Aufnahmeliste; Befehl zum Setzen des Zeitfensters; Status „Notiz offen“. Spezifikation in `docs/protocol.md`, Testvektoren in `tests/vectors/` für C, Python und Dart.
- CLI `dictula pull`: holt nur abgeschlossene Notizen und fügt die Segmente zu einer Ogg-Opus-Datei + JSON zusammen (Segmentgrenzen im JSON).
- App: Sync holt nur abgeschlossene Notizen, fügt sie zusammen, transkribiert, setzt Titel/Ordner und lädt sie als eine Notiz hoch. Einstellung „Notiz automatisch abschließen nach … min“ in „Gerät & Energie“. Anzeige „Notiz offen“ am Gerätestatus.
- Rückwärtskompatibilität: Alte Aufnahmen ohne Notiz-Felder gelten als abgeschlossene Ein-Segment-Notizen.
- Doku: `docs/architecture.md` (Bedienung, LED-Muster, Zustandstabelle), `docs/flash-format.md`, `docs/protocol.md`, `docs/test-checklist.md`.

**Gehört nicht dazu:**

- Platinenänderungen.
- Segmente nachträglich in der App umsortieren oder teilen.
- Neue Gesten außer den oben genannten (kein Doppelklick).

## Research vorab

- **Zu klärende Fragen:**
  - Wo steht das Abschluss-Kennzeichen, damit ein Stromausfall nie eine Notiz verliert oder doppelt abschließt: im Header des letzten Segments (nachprogrammierbares Bit) oder als eigener Abschluss-Eintrag? Wie rekonstruiert der Mount den offenen Zustand nach Reboot?
  - Wie werden Ogg-Opus-Segmente lückenlos zusammengefügt (Granule-Position, Pre-Skip, Pre-Roll je Segment)? Pause zwischen Segmenten hörbar markieren oder nicht?
  - Wie verhält sich das Zeitfenster im Light Sleep und Deep Sleep (IMU)? Reicht die RTC-Zeitbasis, und weckt ein Timer zum Abschließen, oder wird beim nächsten Aufwachen nachträglich abgeschlossen?
  - Was passiert, wenn der Ringpuffer alte Segmente einer offenen Notiz überschreiben müsste?
  - Bleibt der Kurzklick sofort spürbar (keine zusätzliche Wartezeit), und kollidiert der Abschluss nicht mit der Dreifachklick-Erkennung?
- **Freigabe durch den Nutzer vor der Umsetzung:** ja – Flash-/Protokollformat und LED-Muster vorlegen.

Vorgehen wie in `Roadmap/AGENTS.md`, Abschnitt 3, Punkt 4: aufarbeiten in `docs/research/Task_26-notiz-segmente.md`. **Aufarbeitung:** [docs/research/Task_26-notiz-segmente.md](../../docs/research/Task_26-notiz-segmente.md)

## Umsetzungsschritte

1. Research, Freigabe durch den Nutzer.
2. Spezifikation (`docs/flash-format.md`, `docs/protocol.md`) und Testvektoren in `tests/vectors/`.
3. Firmware-Kern TDD: `button_fsm` / Notiz-Zustandsautomat (Anhängen, Kurzklick-Abschluss, Zeitfenster, Auto-Abschluss-Ereignisse), `dlog`-Felder und Mount-Rekonstruktion, LED-Muster.
4. Firmware-Integration, Einstellung über das Protokoll, Build + Flash, Gerätetest.
5. CLI: Codec für die neuen Felder, Zusammenfügen in `dictula pull`.
6. App: Codec, Sync nur abgeschlossener Notizen, Zusammenfügen, Einstellung und Statusanzeige.
7. Doku und `docs/test-checklist.md` ergänzen.

## Tests

- Firmware (Unity/CTest): Halten mit offener Notiz → gleiche `note_id`, Segment + 1. Kurzklick schließt ab. Zeitfenster läuft ab → Abschluss. USB/Neustart/Speicher voll → Abschluss. Stromausfall mitten im Segment → Notiz nach Mount konsistent. Alte Aufnahmen → Ein-Segment-Notiz. Neue LED-Muster < 10 % Einschaltdauer.
- Testvektoren: Header/Liste mit Notiz-Feldern in C, Python und Dart identisch dekodiert.
- pytest: `dictula pull` fügt drei Segmente zu einer gültigen Ogg-Datei zusammen (Dauer = Summe), offene Notizen werden nicht geholt.
- flutter_test: Sync übernimmt nur abgeschlossene Notizen; eine Notiz aus mehreren Segmenten ergibt einen Eintrag, ein Transkript, einen Upload; Einstellung wird gesendet.
- Gerät/Handy (Nutzer): dreimal halten, Kurzklick → eine Notiz in der App; Zeitfenster abwarten → Notiz erscheint ohne Klick.

## Akzeptanzkriterien

- Mehrere Haltevorgänge bis zum Kurzklick ergeben in CLI und App genau eine Notiz mit lückenlosem Audio und einem Transkript.
- Eine vergessene offene Notiz schließt sich nach dem Zeitfenster und wird synchronisiert.
- Kein Datenverlust bei Stromausfall (Host-Test der Mount-Rekonstruktion).
- Spezifikation, Testvektoren (drei Sprachen) und `docs/` aktuell; alle Suiten grün (Protokoll- und Flash-Format-Änderung).

## Offene Fragen / Annahmen

- Annahme: Standard-Zeitfenster 10 min; der Nutzer kann es in der App ändern.
- Annahme: Der Dreifachklick darf eine offene Notiz abschließen (einfacher als Sonderfall).
- Offen: Soll die App eine offene Notiz schon vorab anzeigen (ausgegraut, „wird noch aufgenommen“)? Standard: nein, nur den Status „Notiz offen“ am Gerät.

## Notizen zu diesem Task

- **Reihenfolge (2026-12-05):** Auf ausdrücklichen Wunsch des Nutzers („den Task danach direkt um und flash das Ganze“) direkt nach dem Anlegen umgesetzt, vor Task_24 und parallel zu `RUN_Task_25` (KiCad, andere Session, keine gemeinsamen Dateien). Damit gab es kurzzeitig zwei `RUN_`-Dateien – bewusste Ausnahme.
- **Freigabe Format:** Der Nutzer wollte sofort umgesetzt haben; Format und LED-Muster wie im Research-Dokument entschieden, ohne separate Vorlage.
- **Nutzerwunsch während der Umsetzung:** „bei jedem Zusammenführen einen kleinen Piepton, damit man merkt, wo die Abschnitte unterbrochen waren“ → `dictula_core/beep`, Firmware legt ihn vor jedes Folgesegment.
- **Gerätetest über USB (2026-12-05, Firmware-Build 13, COM5):** Boot ok, `notes closed after boot: 0`. `REC 2` zweimal → Log `segment rec=45 note=45`, `segment rec=46 note=45`; `dictula status` „Notiz offen“, LIST leer. Nach Neustart (Flash) `notes closed after boot: 1`, LIST zeigt rec 45 und 46 („Notiz 45“), `dictula pull` → eine Datei `dictula_r000045.opus`, 6,28 s, 2 Segmente, beide bestätigt. Mit Piepton-Firmware wiederholt (rec 47/48): 6,16 s, 2 Segmente. Piepton nicht abgehört (kein Decoder am PC) → Nutzer-Prüfung 1.13.
- Offen für den Nutzer: `docs/test-checklist.md` 1.12–1.15 (Taster, Piepton, Zeitfenster, App).

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitt "Abschluss- und Archivierungs-Workflow".

- [x] Falls vorhanden: "Research vorab" abgeschlossen und verlinkt
- [x] Alle Akzeptanzkriterien erfüllt, Tests liegen permanent in `tests/` und laufen grün (Praxis am Gerät/Handy durch Nutzer offen)
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks und `Roadmap/README.md` geprüft und bei Bedarf angepasst
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Flash-Format Version 2 (`note_off` Byte 18, `note_end` Byte 41), `dlog_mark_note_end`, `dlog_close_dangling_notes` beim Mount; `note_fsm` + `main/notes.c`; LED „Segment“ (grün 60 ms), Kurzklick zeigt „Gespeichert“ beim Abschließen; LIST verbirgt die offene Notiz, `note_off` im LIST-Eintrag, STATUS-Bit 3, CONFIG 6 `note_timeout_min` (1–60, Default 10); Piepton vor Folgesegmenten (zusätzlich, Nutzerwunsch). CLI `pull` und App-Sync fügen Segmente zu einer Datei, JSON mit `segments`, COMMIT je Segment. App-Regler „Notiz automatisch abschließen nach“ in der Karte AUFNAHME (bestehende Slider-Komponente, kein neues Design-Element). Advertising-Fenster nach einem einzelnen Segment entfällt; stattdessen nach automatischem Abschluss. Firmware-Build 13.
- **Learnings & Stolpersteine:** `dictula_core` sammelt Quellen per GLOB → nach neuen `.c`-Dateien `idf.ps1 reconfigure`, sonst Linkerfehler. `clang-format` und Python-`write_text` auf Windows erzeugen CRLF; das Repo ist LF, nur `tests/vectors/protocol/frames.*` sind CRLF eingecheckt – vor dem Commit `git diff --stat --ignore-cr-at-eol` vergleichen.
- **Wichtige Entscheidungen und ihre Gründe:** siehe Research-Dokument (Abstand statt absoluter ID, Byte 41 außerhalb der CRC, Neustart schließt ab, Rahmen-Version bleibt 1).
- **Auswirkungen auf Folge-Tasks:** Task_24 (Sync bei geschlossener App): Das Gerät advertised jetzt nach Kurzklick bzw. automatischem Notiz-Abschluss, nicht mehr nach jedem Segment – genau dann soll das Handy aufwachen.
- **Hinweise zu Tests und Befehlen:** Dev-Befehl `REC <s>` erzeugt Segmente; Notiz über `console --reset` (Neustart) oder `config set note_timeout_min=1` schließen; `dictula status --list` zeigt „Notiz N“ bei Folgesegmenten.
- **Nachtrag (2026-12-05, Build 14, nach Praxistest des Nutzers):** Notizen blieben offen, weil ein Klick von 300 ms bis zur Hold-Schwelle als „Abbruch“ zählte, und dann kam am Handy nichts an. Seitdem gilt: Jeder Druck kürzer als die Hold-Schwelle schließt ab (`button_is_tap`). Ein Tipp, während das letzte Segment noch geschrieben wird, schließt die Notiz erst nach dem Speichern (`note_request_close`/`note_segment_done`); `recorder_cancel` verwirft nur noch den Pre-Roll. Neuer Befehl `NOTE_CLOSE` (0x0C): „Synchronisieren“ in der App und `dictula pull` schließen die offene Notiz ab, der automatische Sync beim Verbinden nicht. Advertising (60 s) nach jedem Segment ist zurück, damit die App erreichbar ist. Am Gerät geprüft: `REC 2` ×2 → Notiz offen, LIST leer; `NOTE_CLOSE` → OK, LIST zeigt 59+60 als eine Notiz, Bit 3 aus (Testsegmente danach per DISCARD entfernt). Hinweis zu Task_24: Das Gerät advertised wieder nach jedem Segment.
