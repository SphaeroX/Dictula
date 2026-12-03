# ADR 0001: Upload nach Cloudflare R2 direkt mit Bucket-Token

- **Status:** angenommen (Task_18, 2026-12-03); vom Agenten vorgeschlagen, vom Nutzer bestätigt: „Ja, passt alles, du darfst selbstständig entscheiden.“ (2026-12-03) Ein späterer Wechsel auf den Worker-Weg ändert das Bucket-Layout nicht.
- **Kontext:** Die App muss Transkript (`.md`) und Audio jeder Aufnahme in die Cloud bringen, damit eine Claude-Routine sie verarbeitet. Möglich sind (a) direkter Upload über die S3-API von R2 mit einem auf einen Bucket begrenzten API-Token oder (b) ein Cloudflare Worker, der kurzlebige, signierte Upload-URLs ausstellt.

## Entscheidung

(a) Direkter Upload über die S3-API (`PUT`, AWS Signature V4, Region `auto`) mit einem **R2-API-Token, das nur „Object Read & Write“ auf genau diesen Bucket** erlaubt.

- Kein zusätzlicher Dienst, nichts zu deployen oder zu betreiben; ein Nutzer, ein Handy.
- Der Schaden bei Verlust des Handys ist auf diesen einen Bucket begrenzt; das Token lässt sich im Cloudflare-Dashboard sofort widerrufen.
- Zugangsdaten liegen nur im Android Keystore (`flutter_secure_storage`), nie im Repo, in Dateien oder Logs.
- SigV4 ist ohne SDK selbst implementiert (Dart `app/lib/upload/sigv4.dart`, Python `tools/dictula_cli/r2.py`) und gegen die Beispiele der AWS-Doku getestet (`tests/vectors/s3/`).

Verworfen: (b) Worker – sinnvoll bei mehreren Geräten/Nutzern oder wenn kein Schlüssel auf dem Handy liegen soll; dafür ein weiterer Dienst mit eigener Authentisierung (die dann doch ein Geheimnis auf dem Handy braucht).

## Bucket-Layout

| Präfix | Inhalt | Schreibt |
|---|---|---|
| `inbox/JJJJ/MM/<JJJJ-MM-TT_hhmmssZ>_r<id>[_zeit-geschaetzt].md` | Transkript mit YAML-Frontmatter | App |
| `inbox/…/<gleicher Name>.opus` (bzw. `.wav`) | Audio | App |
| `results/JJJJ/MM/<gleicher Name>.md` | Ergebnis der Routine | Claude-Routine |
| `processed/JJJJ/MM/<gleicher Name>.json` | Marker „verarbeitet“ (`source`, `result`, `processed_at`) | Claude-Routine |

- Zeitstempel in UTC; Startzeit laut Gerät, sonst geschätzt (Suffix `_zeit-geschaetzt`).
- Der Schlüssel wird beim ersten Upload festgelegt und lokal in `<name>.upload.json` gemerkt; Wiederholungen und „Erneut hochladen“ überschreiben dieselben Objekte (idempotent, keine Duplikate).
- Hochgeladen wird erst, wenn das Transkript existiert (Task_17).

## Folgen

- Einrichtung: `docs/cloud-setup.md`. Routine: `pipeline/routine.md`.
- Ein späterer Wechsel auf einen Worker ersetzt nur `R2ObjectStore` in der App (Schnittstelle `ObjectStore`).
