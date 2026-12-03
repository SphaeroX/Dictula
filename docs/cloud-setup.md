# Cloud-Ablage (R2) und Claude-Routine einrichten

> Wann lesen: wenn du den Bucket, das API-Token oder die Claude-Routine einrichtest oder änderst. Entscheidung und Layout: `docs/adr/0001-r2-upload.md`.

## 1. Bucket und Token (Cloudflare-Dashboard)

1. R2 → **Create bucket**, Name z. B. `dictula-inbox`, Standort automatisch. Kein öffentlicher Zugriff.
2. R2 → **Manage R2 API Tokens** → **Create API token**:
   - Berechtigung **Object Read & Write**, beschränkt auf **diesen Bucket**.
   - Für die App ein Token, für die Claude-Routine ein **zweites** Token (getrennt widerrufbar).
3. Notieren: **Access Key ID**, **Secret Access Key** (wird nur einmal angezeigt) und den **S3-Endpoint** `https://<konto-id>.r2.cloudflarestorage.com`.

## 2. App

Einstellungen (Zahnrad) → **Cloud-Ablage** → Endpoint, Bucket, Zugangsschlüssel-ID, geheimer Schlüssel → **Speichern**. Die Werte liegen nur im Android Keystore. Danach lädt die App nach jeder Transkription automatisch hoch; Status „Hochgeladen“ in Liste und Detail, dort auch „Erneut hochladen“.

## 3. Vom PC prüfen (optional)

```powershell
$env:DICTULA_R2_ENDPOINT = "https://<konto-id>.r2.cloudflarestorage.com"
$env:DICTULA_R2_BUCKET = "dictula-inbox"
$env:DICTULA_R2_ACCESS_KEY = "<id>"
$env:DICTULA_R2_SECRET_KEY = "<geheim>"
uv run dictula r2 inbox
```

Die Werte nur in der Shell setzen, nie in Dateien im Repo (öffentlich).

## 4. Claude-Routine

Anleitung und Prompt: `pipeline/routine.md`. In der Umgebung der Routine dieselben vier `DICTULA_R2_*`-Variablen als Geheimnisse hinterlegen (Routine-Token aus Schritt 1). Die Routine arbeitet mit diesem Repository und ruft `uv run dictula r2 …` auf.

---
Pflege: Bei Änderungen am Bucket-Layout ADR 0001, `pipeline/routine.md`, App (`upload_queue.dart`) und CLI (`r2.py`) gemeinsam ändern.
