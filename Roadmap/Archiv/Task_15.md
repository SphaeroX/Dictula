# Task_15: Screen „Gerät & Energie“ entwerfen (Abnahme)

> ## ⚠️ PFLICHT – BEVOR DU IRGENDETWAS ANDERES TUST
>
> 1. **Lies als Allererstes die Datei `AGENTS.md` im übergeordneten Ordner `Roadmap/`** (von hier: `../AGENTS.md`) und befolge sie strikt, insbesondere den Abschnitt "Design-Abnahme".
> 2. **Deine allererste Aktion** ist, diese Datei in `RUN_Task_15.md` umzubenennen, um den Task als laufend zu markieren. Das passiert **noch bevor irgendetwas erstellt** wird.

**Typ: Design-Abnahme** – Dieser Task schreibt keinen Anwendungscode. Er ist erst fertig, wenn der Nutzer das Design ausdrücklich abgenommen hat.

## Ziel

Der Einstellungs-Screen für Gerät und Energie ist auf Basis des Design-Systems entworfen und vom Nutzer abgenommen, bevor er in Task_16 gebaut wird.

## Kontext & Abhängigkeiten

- **Voraussetzung:** Task_02 archiviert. Die Parameter stammen aus Task_10 (Firmware-Konfiguration).
- **Vorgaben aus dem Interview:** Ruhig & werkzeughaft, hell/dunkel. Inhalte aus der Architektur: Verbindungsstatus, Firmware-Version, Speicherfüllstand, geschätzter Akkustand (mit Hinweis „Schätzung“), Sleep-Modus (LIGHT_BUTTON / DEEP_IMU) mit geschätzter Standby-Dauer und Hinweis zur Erreichbarkeit im Deep-Modus, IMU-Schwelle (3 Stufen), IMU-Quelle (Bewegung/Tap/beides), Wachfenster, Haltezeit (0,5–2 s), Bonding löschen, „Akku geladen“-Knopf, Platzhalter für Firmware-Update (Task_19).

## Umfang

**Gehört dazu:**

- Screen mit allen genannten Inhalten und Zuständen (verbunden, nicht verbunden, Einstellung wird übertragen, Fehler).

**Gehört nicht dazu:**

- Anwendungscode jeder Art, auch keine Theme- oder Token-Datei im Code (das übernimmt der erste Code-Task).

- Änderungen an den Kern-Screens, außer der Nutzer wünscht es.

## Umsetzungsschritte

1. Das Design als Claude-Design-Artefakt anlegen: Artifact-Tool mit `action: "quickstart"` aufrufen (für Screens `intent: "design"`, mit dem abgenommenen Design-System als Grundlage) und den dort genannten Typ verwenden. Ohne Artifact-Tool eine eigenständige HTML-Datei unter `docs/design/` anlegen.
- Parameter und Wertebereiche aus `docs/protocol.md` bzw. Task_10-Erkenntnissen übernehmen.
- Fehlende Komponenten zuerst im Design-System-Artefakt ergänzen und abnehmen lassen.
- Dem Nutzer den Link nennen, die wichtigsten Entscheidungen kurz erklären und ausdrücklich um Abnahme oder Änderungswünsche bitten.
- Änderungswünsche am selben Artefakt umsetzen und erneut vorlegen, bis der Nutzer ausdrücklich zustimmt.
- Abnahme unten im Abschnitt "Abnahme" dokumentieren, Link und Stand in `Roadmap/README.md` unter "Design-Referenz" eintragen, die abgenommenen Werte in `docs/design.md` festhalten.

## Abnahme

Ersetzt bei diesem Task die automatisierten Tests. Erst ausfüllen, wenn der Nutzer ausdrücklich zugestimmt hat; der Agent erklärt das Design nie selbst für abgenommen.

- **Abgenommen am:** 2026-12-03
- **Artefakt (Link/Pfad, Stand):** https://claude.ai/artifact/P8k2qmni4vnLCLwNYpq7a5 (Version 7)
- **Zustimmung des Nutzers (wörtlich):** „Passt fahre fort“ (Antwort auf die Frage, ob der Entwurf „Gerät & Energie“ so passt)
- **Änderungen gegenüber dem ersten Entwurf:** keine.

## Akzeptanzkriterien

- Screen liegt in Hell und Dunkel mit allen Zuständen vor.
- `docs/design.md` um den Screen ergänzt.
- Der Nutzer hat das Design ausdrücklich abgenommen; der Abschnitt "Abnahme" ist vollständig ausgefüllt.
- `Roadmap/README.md` (Abschnitt "Design-Referenz") und `docs/design.md` enthalten den abgenommenen Stand.

## Offene Fragen / Annahmen

Keine.

## Notizen zu diesem Task

- **Entwurf (2026-12-03, Abnahme offen):** https://claude.ai/artifact/P8k2qmni4vnLCLwNYpq7a5 – Zustände verbunden, nicht verbunden, wird übertragen, Fehler, Kopplung löschen (Dialog), dazu eine Dunkel-Reihe. Werte aus `docs/design/tokens.json`, Komponenten aus dem abgenommenen System (Karte, SegmentedButton, Slider, Banner, Snackbar, Dialog, Danger-Text-Button).
- **Inhaltliche Entscheidungen zur Abnahme:** Schlafmodus als „Knopf“ (LIGHT_BUTTON) / „Bewegung“ (DEEP_IMU) mit Standby-Schätzung aus `docs/architecture.md` (33 bzw. 52–74 Tage) und Hinweis zur Erreichbarkeit; IMU-Einstellungen nur sichtbar bei „Bewegung“; „Tippen“/„Beides“ als Wecken-Quelle ausgegraut (Firmware kennt nur Bewegung, `docs/protocol.md` key 4); Haltezeit 0,5–2 s, Wachfenster 15 s–10 min; Akku ausdrücklich als Schätzung; „Akku ist voll“ braucht einen neuen Protokollbefehl (Task_16); Firmware-Update als Platzhalter (Task_19); Kopplung löschen mit Bestätigungsdialog.

Taskspezifische Informationen während der Arbeit hier festhalten. Taskübergreifendes gehört in `Roadmap/README.md`.

## Abschluss-Checkliste

Reihenfolge und Details stehen in `AGENTS.md`, Abschnitte "Design-Abnahme" und "Abschluss- und Archivierungs-Workflow".

- [x] Design vom Nutzer ausdrücklich abgenommen, Abschnitt "Abnahme" ausgefüllt
- [x] `Roadmap/README.md` (Design-Referenz) und `docs/design.md` aktualisiert
- [x] Abschnitt "Erkenntnisse für Folge-Agenten" unten ausgefüllt
- [x] Folge-Tasks geprüft: UI-Tasks verweisen auf das abgenommene Design
- [x] Datei ohne `RUN_` nach `Roadmap/Archiv/` verschoben

## Erkenntnisse für Folge-Agenten

- **Umgesetzt (und Abweichungen vom Plan):** Ein Screen mit fünf Zuständen (verbunden, nicht verbunden, wird übertragen, Fehler, Kopplung löschen) hell und dunkel, als eigenes Canvas-Artefakt; ein Artboard mit Varianten-Prop, die anderen importieren es. Keine neuen Komponenten nötig (Slider und SegmentedButton aus dem abgenommenen System).
- **Wichtige Design-Entscheidungen und ihre Gründe:** Gruppen GERÄT / AUFNAHME / ENERGIE / WARTUNG als Karten; Schlafmodus als SegmentedButton „Knopf“/„Bewegung“ mit Standby-Schätzung und Hinweis zur Erreichbarkeit; IMU-Einstellungen nur im Modus „Bewegung“; nicht unterstützte Optionen sichtbar, aber ausgegraut (Tippen/Beides); Akku immer als Schätzung gekennzeichnet; Änderungen werden sofort übertragen (Spinner im Segment + Snackbar), Fehler als Banner + Snackbar mit „Erneut versuchen“; ohne Verbindung zuletzt gelesene Werte gedimmt.
- **Was der Nutzer ausdrücklich wollte oder abgelehnt hat:** ohne Änderungswünsche abgenommen.
- **Auswirkungen auf Folge-Tasks (Tokens, Komponenten, Screens):** Task_16 baut den Screen; „Akku ist voll“ braucht einen neuen Protokollbefehl bzw. CONFIG-Schlüssel. Task_19 ersetzt die Zeile „Firmware-Update – kommt später“ durch Dateiauswahl + Fortschritt (gleiche Karte, Muster SyncProgress).
