# Task_26: Notiz aus mehreren Aufnahme-Segmenten

> Wann lesen: bevor du `note_fsm`, `main/notes.c`, die Notiz-Felder in `dlog` oder das Zusammenfügen in CLI/App änderst.

## Fragen und Entscheidungen

**Wo steht das Abschluss-Kennzeichen?** Im bisher ungenutzten Byte 41 des Headers, im ersten vorhandenen Chunk des letzten behaltenen Segments. Byte 41 liegt außerhalb der Header-CRC (wie `closed`, `synced`), lässt sich also jederzeit von 0xFF auf 0x00 programmieren. Ein eigener Abschluss-Sektor hätte 4 KB pro Notiz gekostet und eine neue Sektorart gebraucht.

**Wie verweist ein Segment auf seine Notiz?** `note_off` = `rec_id` − `note_id` im reservierten Feld bei Byte 18 (u16, innerhalb der Header-CRC, beim Öffnen geschrieben). Eine absolute `note_id` (u32) passte nicht in die freien Bytes; ein Abstand reicht, weil die Firmware Segmente einer Notiz immer mit aufsteigenden `rec_id` schreibt. Abstand ≥ 0xFFFF → neue Notiz (praktisch unerreichbar).

**Stromausfall.** Header und Abstand werden atomar mit dem Header geschrieben. Fehlt die Abschlussmarke, schließt der Mount die Notiz an ihrem letzten Segment (`dlog_close_dangling_notes`). Ein Neustart verliert also nie eine Notiz, er schließt sie höchstens früher ab. Doppelt abschließen ist harmlos (0x00 auf 0x00).

**Zeitfenster im Schlaf.** Im Light Sleep wacht die Hauptschleife spätestens alle 60 s auf (`power_wait_timeout_ms`); das Zeitfenster wird dort geprüft (≤ 1 min Verzögerung). Deep Sleep ist beim C3 ein Neustart: Die Notiz schließt beim nächsten Mount. Ein RTC-Timer extra fürs Zeitfenster lohnt nicht.

**Ringpuffer.** Segmente einer offenen Notiz sind CLOSED (nicht synchronisiert) und werden nie überschrieben. Ist der Speicher voll, schließt die Firmware die Notiz, damit das Handy sie abholen und Platz schaffen kann.

**Kurzklick.** Kein neuer Gestenwartezustand: Der Kurzklick schließt sofort ab, der Dreifachklick bleibt unverändert (sein erster Klick schließt ebenfalls ab). Ein versehentlicher Klick teilt höchstens eine Notiz in zwei.

**Zusammenfügen von Opus.** Die Pakete der Segmente werden in eine Ogg-Datei verkettet, Pre-Skip nur vom ersten Segment. Jedes Segment startet mit frischem Encoder-Zustand; der Übergang (≈ 6,5 ms Einschwingen) liegt im Piepton, ist also nicht als Knacken in der Sprache hörbar. Granule-Positionen zählt der Ogg-Writer fortlaufend über alle Pakete.

**Piepton (Nutzerwunsch).** Firmware legt vor jedes Folgesegment 150 ms Sinus 880 Hz, 10 ms linear ein- und ausgeblendet, Amplitude 6000 (≈ −15 dBFS). Erzeugt im Rekorder vor dem Pre-Roll, damit CLI und App ohne eigenen Opus-Encoder auskommen und der Ton auch in einzeln abgerufenen Segmenten steht. Für die Spracherkennung ist ein reiner Ton Nicht-Sprache.

**Protokoll.** Das reservierte u16 am Ende des LIST-Eintrags wird `note_off`; Rahmen-Version bleibt 1, weil alte Hosts das Feld ignorieren und dann jedes Segment als eigene Aufnahme sehen (abwärtskompatibel). Neu: STATUS-Bit 3 „Notiz offen“, CONFIG-Schlüssel 6 `note_timeout_min`.

## Testorakel

- `tests/firmware/test_dlog.c`: Verweis über Remount, Lücken in `rec_id`, Abschlussmarke persistent, Version 1 = abgeschlossene Einzelnotiz, offene Notizen beim Mount schließen.
- `tests/firmware/test_note_fsm.c`: Anhängen, Kurzklick, Zeitfenster (auch Timer-Überlauf), Verbergen in LIST.
- `tests/firmware/test_beep.c`: Länge, Frequenz (Nulldurchgänge), Amplitude, weiche Ränder.
- `tests/vectors/protocol/`: LIST-Eintrag mit `note_off` = 3, CONFIG 6.
- `tests/tools/test_pull.py`, `tests/app/test/sync/sync_engine_test.dart`: drei Segmente → eine Datei, Fortsetzen über Segmente, Teil-COMMIT.
