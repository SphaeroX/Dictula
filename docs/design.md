# Design (abgenommen)

> Wann lesen: bevor du an der Oberfläche der App arbeitest. Gestaltungswerte nur aus den Tokens unten (Code: `app/lib/ui/theme/`), nie fest im Widget.

Abgenommen am 2026-12-03 („Sieht alles gut aus mach weiter“). Design-System: https://claude.ai/artifact/FZRB2zEAxE3FTC3CgxK2z6 · Kern-Screens: https://claude.ai/artifact/1jfWL8Mv6CoXr4M2FHHEpf. Maschinenlesbare Tokens: `docs/design/tokens.json` (Quelle für Theme und Test).

## Grundsätze

- Ruhig und werkzeughaft: viel Weißraum, klare Listen, **eine** Akzentfarbe (`primary`, Petrol). Nie zwei gefüllte Buttons auf einem Screen.
- Status immer als Icon + Wort + Farbe; Farbe trägt nie allein Information. `record` (Rot) nur für „Gerät nimmt auf“, Fehler nutzen `error`.
- Flach: Ebenen über surface-Töne; Schatten nur für Snackbar (`elevation-2`) und Dialog (`elevation-3`).
- Hell/Dunkel folgt der Android-Systemeinstellung. Alle Textpaare ≥ 4,5:1 (WCAG AA).
- Sprache: Deutsch, Du-Form, kurz; Buttons sagen, was passiert; Fehler sagen, was zu tun ist; geschätzte Zeiten tragen „Zeit geschätzt“.
- Abbildung auf Flutter Material 3: Farb-Token = Feld von `ColorScheme` (kebab → camelCase); Statusfarben als `ThemeExtension<DictulaStatusColors>`; Typo-Stile = `TextTheme`-Namen, `time-display` eigener Stil; Abstände/Radien als Konstanten `DictulaSpace`/`DictulaRadius`.

## Farben

| Token | Hell | Dunkel | Verwendung |
|---|---|---|---|
| `surface` | `#F7F8F8` | `#111415` | Seitenhintergrund (M3 surface). |
| `surface-container-low` | `#FFFFFF` | `#171B1C` | Listen, Karten, Player-Leiste (M3 surfaceContainerLow). |
| `surface-container` | `#EFF1F1` | `#1D2223` | Eingabefelder, Geräte-Pille (M3 surfaceContainer). |
| `surface-container-high` | `#E6E9E9` | `#262C2D` | Dialoge, gedrückte Listeneinträge (M3 surfaceContainerHigh). |
| `on-surface` | `#161A1B` | `#E3E7E8` | Primärtext auf allen surface-Tönen. |
| `on-surface-variant` | `#4A5254` | `#B3BCBE` | Sekundärtext, Metadaten, Icons auf surface-Tönen. |
| `outline` | `#737B7D` | `#8A9395` | Rahmen von Eingabefeldern und Outline-Buttons (mind. 3:1). |
| `outline-variant` | `#D3D8D9` | `#3A4244` | Trennlinien zwischen Listeneinträgen; dekorativ. |
| `primary` | `#1F5E6A` | `#8ACFDB` | Die eine Akzentfarbe (Petrol): Hauptaktion, aktive Zustände, Fortschritt, Fokusring. |
| `on-primary` | `#FFFFFF` | `#00363F` | Text und Icons auf primary. |
| `primary-container` | `#CDE7EC` | `#1C4D57` | Tonal-Buttons, gewähltes Segment, Fortschritts-Spur. |
| `on-primary-container` | `#0B3A42` | `#CDEFF5` | Text auf primary-container. |
| `error` | `#B3261E` | `#F2B8B5` | Fehlertext, Fehlerrahmen, Löschen-Aktion. |
| `on-error` | `#FFFFFF` | `#601410` | Text auf error. |
| `error-container` | `#F9DEDC` | `#8C1D18` | Hintergrund von Fehlermeldungen und Fehler-Chip. |
| `on-error-container` | `#410E0B` | `#F9DEDC` | Text auf error-container. |
| `record` | `#C62828` | `#FF6B6B` | Ausschließlich: Gerät nimmt gerade auf (Punkt-Indikator). Nie als Akzent. |
| `inverse-surface` | `#2B3132` | `#E3E7E8` | Snackbar-Hintergrund. |
| `inverse-on-surface` | `#EEF1F1` | `#1D2223` | Text auf inverse-surface. |
| `inverse-primary` | `#8ACFDB` | `#1F5E6A` | Aktion in der Snackbar. |
| `status-device` | `#6E4700` | `#F2C46B` | Status „auf dem Gerät“: Text/Icon im Chip, auf status-device-container. |
| `status-device-container` | `#FBEFD5` | `#3A2E10` | Status „auf dem Gerät“: Chip-Hintergrund. |
| `status-synced` | `#1F4E8C` | `#A9C7F2` | Status „synchronisiert“: Text/Icon, auf status-synced-container. |
| `status-synced-container` | `#DDE8F7` | `#1B2D47` | Status „synchronisiert“: Chip-Hintergrund. |
| `status-transcribed` | `#4A3F8F` | `#C9BFF5` | Status „transkribiert“: Text/Icon, auf status-transcribed-container. |
| `status-transcribed-container` | `#E6E2F6` | `#2E2850` | Status „transkribiert“: Chip-Hintergrund. |
| `status-uploaded` | `#1E6B3A` | `#9AD8AE` | Status „hochgeladen“: Text/Icon, auf status-uploaded-container; Verbindungspunkt. |
| `status-uploaded-container` | `#DCEFE2` | `#173726` | Status „hochgeladen“: Chip-Hintergrund. |
| `scrim` | `rgba(0, 0, 0, 0.32)` | `rgba(0, 0, 0, 0.6)` | Abdunklung hinter Dialogen. |

## Typografie (Roboto, Systemschrift; Ziffern tabellarisch)

| Stil | Größe/Zeile | Gewicht | Spationierung | Verwendung |
|---|---|---|---|---|
| `time-display` | 44px/52px | 300 | 0 | Große Zeitanzeige im Player; tabellarische Ziffern (tnum). |
| `headline-small` | 24px/32px | 400 | 0 | Seitentitel in der großen App-Bar. |
| `title-large` | 22px/28px | 400 | 0 | Dialogtitel, Titel der kleinen App-Bar. |
| `title-medium` | 16px/24px | 500 | 0.15px | Erste Zeile eines Listeneintrags. |
| `body-large` | 16px/24px | 400 | 0 | Fließtext, Transkript. |
| `body-medium` | 14px/20px | 400 | 0 | Metadaten, zweite Zeile im Listeneintrag. |
| `label-large` | 14px/20px | 500 | 0.1px | Button-Beschriftung. |
| `label-medium` | 12px/16px | 500 | 0.5px | Status-Chip, Feldlabel. |
| `body-small` | 12px/16px | 400 | 0.4px | Hilfstexte, Fußnoten. |

## Abstände (4-px-Raster)

| Token | Wert | Verwendung |
|---|---|---|
| `space-1` | `4px` | Icon zu Text in Chips. |
| `space-2` | `8px` | Abstand zwischen Chips und Buttons in einer Reihe. |
| `space-3` | `12px` | Listeneintrag vertikal. |
| `space-4` | `16px` | Seitenrand, Listeneintrag horizontal, Karten-Innenabstand. |
| `space-6` | `24px` | Dialog-Innenabstand, Abstand zwischen Abschnitten. |
| `space-8` | `32px` | Leerzustand, große Gruppen. |

## Radien

| Token | Wert | Verwendung |
|---|---|---|
| `radius-sm` | `8px` | Status-Chip, Eingabefeld, Snackbar. |
| `radius-md` | `12px` | Listen-Karte, Player-Leiste, Sync-Karte. |
| `radius-lg` | `28px` | Dialoge (M3 extraLarge). |
| `radius-full` | `999px` | Buttons, Schalter, Fortschrittsbalken, Geräte-Pille. |

## Schatten

| Token | Wert | Verwendung |
|---|---|---|
| `elevation-0` | `none` | Alles, was im Layout liegt. |
| `elevation-2` | hell `0 1px 2px rgba(0, 0, 0, 0.18), 0 2px 6px rgba(0, 0, 0, 0.10)`, dunkel `0 1px 2px rgba(0, 0, 0, 0.5), 0 2px 6px rgba(0, 0, 0, 0.3)` | Snackbar. |
| `elevation-3` | hell `0 4px 8px rgba(0, 0, 0, 0.12), 0 1px 3px rgba(0, 0, 0, 0.2)`, dunkel `0 4px 8px rgba(0, 0, 0, 0.5), 0 1px 3px rgba(0, 0, 0, 0.6)` | Dialog. |

## Zustände (Deckkraft)

| Token | Wert | Verwendung |
|---|---|---|
| `state-hover` | `0.08` | Overlay in der Inhaltsfarbe für Hover. |
| `state-pressed` | `0.12` | Overlay für gedrückt (M3 pressed). |
| `state-disabled-content` | `0.38` | Deckkraft deaktivierter Inhalte. |
| `state-disabled-container` | `0.12` | Deckkraft deaktivierter Container (in on-surface). |

Touch-Ziele ≥ 48 dp. Icons: Material Symbols Rounded, Outline, 24 dp (Chips 16 dp).

## Komponenten

| Komponente | Festlegung |
|---|---|
| Button | Filled (Hauptaktion), Tonal, Outlined, Text, Danger (Löschen), IconButton 48 dp, FAB tonal; 40 dp hoch, Pille, `label-large`; gedrückt 12 % Overlay, Fokus 2-dp-Ring `primary`, deaktiviert 38 %/12 %. |
| StatusChip | 24 dp, `radius-sm`, Icon 16 dp + Wort; device/synced/transcribed/uploaded/error + neutraler Busy-Chip mit Spinner; zeigt nur den weitesten Status. |
| RecordingTile | M3 ListTile ≥ 72 dp: Leading 40-dp-Kreis (Mikro, Fehler: `error-container`), Titel Uhrzeit (`title-medium`), Zeile 2 Größe + „Zeit geschätzt“, Trailing Dauer über StatusChip; Trennlinie `outline-variant`; Liste auf `surface-container-low`, `radius-md`; Abschnittsköpfe HEUTE/GESTERN/Datum. |
| SyncProgress | Karte `surface-container-low`: Kopfzeile was/wie viel, 4-dp-Leiste `primary` auf `primary-container`, Fußzeile Bytes/Restzeit; Fehler in `error`. |
| PlayerBar | Karte: `time-display`, Slider (4-dp-Spur, 20-dp-Griff), Zeiten, ±10 s IconButtons, Play/Pause 64 dp `primary`. |
| TextField | 48 dp, gefüllt `surface-container`, Rahmen `outline`, Label darüber; Fokus 2 dp `primary`; Fehler 2 dp `error` + Hilfetext. |
| Switch/SegmentedButton | M3 Switch als ganze Zeile (`SwitchListTile`); SegmentedButton 40 dp, gewählt `primary-container`. |
| Dialog | M3 AlertDialog `surface-container-high`, `radius-lg`, `elevation-3`; Titel als Frage; gefährliche Aktion in `error`, ganz rechts. |
| Snackbar | floating, `inverse-surface`, `radius-sm`, Aktion `inverse-primary`; nie für Fehler mit Entscheidung. |
| AppBar + Geräte-Pille | Startscreen große App-Bar „Aufnahmen“ mit Geräte-Pille (Punkt: verbunden `status-uploaded`, getrennt `outline`, nimmt auf `record`), Zahnrad; Unterseiten kleine App-Bar. Keine Bottom-Navigation. |
| Muster aus den Screens | Fehler-Banner (`error-container`, Icon + fetter Titel + Hinweis), Speicherzeile (Meter wie Geräte-Pille), Leerzustand (48-dp-Icon, Titel `title-large`, Text `body-medium`), Schritt-Punkte im Einrichtungsablauf, Extended FAB „Synchronisieren“. |

## Screens (Task_02)

| Screen | Zustände | Komponenten |
|---|---|---|
| Aufnahmeliste + Sync | normal mit Sync-Fortschritt; leer; Gerät nicht erreichbar (Banner + FAB „Synchronisieren“) | AppBar groß + Geräte-Pille, Speicherzeile, SyncProgress, RecordingTile mit StatusChip, Banner, Extended FAB |
| Aufnahme-Detail | mit Transkript; wird transkribiert (Busy-Chip + Fortschritt); Lösch-Dialog | AppBar klein (Zurück, Teilen, Mehr), PlayerBar, StatusChip, Transkript (`body-large`), Metadaten-Liste, Tonal „Erneut hochladen“, Danger „Löschen“, Dialog |
| Einrichtung / Pairing | 1 Geste erklären (Dreifachklick); 2 Suche/Kopplung; 3 Erfolg + Hinweis auf die Cloud-Ablage (Felder als Vorschau; eingerichtet wird über Einstellungen → „Cloud-Ablage“, Task_18); Fehler (Fenster geschlossen) | Schritt-Punkte, Geräte-Illustration aus Flächen, Gefunden-Karte mit Spinner, SyncProgress, TextField, Banner, Filled/Text-Buttons |

### Gerät & Energie (Task_15, abgenommen 2026-12-03, https://claude.ai/artifact/P8k2qmni4vnLCLwNYpq7a5)

| Zustand | Inhalt |
|---|---|
| verbunden | Kleine App-Bar „Gerät & Energie“ mit Zurück. Karten: **GERÄT** (Name + Punkt `status-uploaded` „Verbunden“, Firmware „Build n“, Speicher mit 4-dp-Meter „x % belegt · y min frei“, Akku mit Meter „ca. x %“ + Hinweis „Schätzung …“ in `body-small` kursiv), **AUFNAHME** (Haltezeit-Slider 0,5–2,0 s, Wert rechts; Schalter „Notiz automatisch abschließen“ (ab Firmware-Build 15, aus = Hinweis „nur per Tipp oder Synchronisieren“), bei an Slider „Abschließen nach“ 1–60 min), **ENERGIE** (SegmentedButton „Knopf“/„Bewegung“, darunter Standby-Schätzung und Info-Hinweis zur Erreichbarkeit; nur bei „Bewegung“: Empfindlichkeit Hoch/Mittel/Niedrig, Wecken durch Bewegung/Tippen/Beides mit Tippen/Beides ausgegraut, Wachfenster-Slider 15 s–10 min), **WARTUNG** („Akku voll geladen?“ + Tonal „Akku ist voll“, Zeile Firmware-Update, Danger-Text „Kopplung löschen“ mit Erklärung). |
| nicht verbunden | Fehler-Banner „Gerät nicht erreichbar“ (Kurzklick, 60 s), Punkt `outline`, „Nicht verbunden · zuletzt …“, Einstellkarten mit 38 % Deckkraft, Knopf „Akku ist voll“ deaktiviert. |
| wird übertragen | Spinner im gewählten Segment, Snackbar „Wird übertragen …“. |
| Fehler | Banner „<Einstellung> nicht übertragen“ (alter Wert gilt), Snackbar „Nicht übertragen“ mit Aktion „Erneut versuchen“. |
| Kopplung löschen | Dialog „Kopplung löschen?“ (Text: beide Seiten vergessen, Aufnahmen bleiben, Dreifachklick zum Neu-Koppeln), Abbrechen / Löschen in `error`. |

### Notizen verwalten (Task_21, 2026-12-05, **ohne Design-Abnahme** auf Anweisung des Nutzers, aus bestehenden Komponenten gebaut)

| Element | Festlegung |
|---|---|
| Auswahlmodus | Langes Drücken auf eine Aufnahme startet ihn. Die kleine App-Bar zeigt Schließen („Auswahl beenden“), „N ausgewählt“, Teilen, In Ordner verschieben und Löschen. Markierte Zeilen haben `secondary-container` als Fläche, im Leading-Kreis steht ein Haken auf `primary`. Antippen markiert und entmarkiert. Der FAB ist ausgeblendet. |
| Ordnerleiste | Horizontale `ChoiceChip`s unter der Speicherzeile: „Alle“, „Unsortiert“, dann die Ordner, zuletzt ein `ActionChip` „Ordner“, der die Verwaltung öffnet. Erscheint nur, wenn es Ordner gibt. Unter „Alle“ steht der Ordnername in Zeile 2 der Aufnahme. |
| Titel | Hat eine Aufnahme einen Titel (manuell oder vom KI-Assistenten), ist er der Zeilentitel, und Zeile 2 beginnt mit der Uhrzeit. |
| Verschieben | Bottom-Sheet mit „Unsortiert“, den Ordnern (Ordner mit KI-Anweisung tragen ein Funken-Icon und „Wird an Claude weitergegeben“) und „Neuer Ordner …“. |
| Ordner-Screen | Kleine App-Bar „Ordner“ mit dem Knopf „Ordner anlegen“. In der Liste stehen Name, Zweck und „An Claude: …“, rechts ein Lösch-Knopf. Der Dialog hat die Felder Name, „Wofür?“ und „Anweisung an Claude (optional)“. |
| Spracherkennung (Task_22) | Kleine App-Bar „Spracherkennung“, Abschnitt „MODELL FÜR TRANSKRIPTE“. Je Modell eine Karte mit Name, „Zweck · Größe“, Status (Aktiv in `primary`), 4-dp-Fortschritt, Fehlergrund in `error` und den Knöpfen Filled „Laden“, Outlined „Verwenden“ und Text „Als aktiv wählen“. Löschen per IconButton mit Dialog. |
| Rauschen entfernen (Task_28) | Im Screen „Spracherkennung“ unter den Modellkarten `SectionLabel` „VORVERARBEITUNG“ und eine Karte mit `SwitchListTile` „Rauschen vor dem Transkript entfernen“ (Untertitel „Nur bei lauter Umgebung, das Original bleibt unverändert“, beim Laden „Modell wird geladen … n %“), darunter `bodySmall` in `on-surface-variant` mit Hinweis und Downloadgröße, bei Fehler in `error`. Bestehende Komponenten. |
| Automatisch synchronisieren (Task_24) | In „Gerät & Energie“ unter der Karte ENERGIE eine eigene Karte mit einem `SwitchListTile` „Automatisch synchronisieren“ (Untertitel „Wenn das Gerät sichtbar wird, auch bei geschlossener App“) und darunter `bodySmall` in `on-surface-variant` mit dem Akku-Hinweis; schlägt die Zuordnung fehl, steht dort der Grund in `error`. Nur ab Android 16 sichtbar. Bestehende Komponenten, kein neues Muster. |
| KI-Assistent (Task_23) | Gleicher Aufbau wie „Spracherkennung“ (Abschnitt „SPRACHMODELL“), darunter „AUTOMATISCH“ als Karte mit zwei `SwitchListTile`s und Outlined „Jetzt bearbeiten“ mit Funken-Icon. Zahnrad-Menü: Eintrag „KI-Assistent“. |
| Löschen (mehrere) | Dialog „N Aufnahmen löschen?“, Abbrechen / Löschen. |

---
Pflege: Neue Komponenten oder Abweichungen erst im Design-Artefakt ergänzen und vom Nutzer abnehmen lassen, dann hier und in den Tokens nachziehen.
