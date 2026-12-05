# App-Release (GitHub Actions)

> Wann lesen: bevor du ein Release der Android-App baust, den Release-Schlüssel anlegst oder `.github/workflows/app-release.yml` bzw. die Signatur in `app/android/app/build.gradle.kts` änderst.

## Ablauf

Workflow `.github/workflows/app-release.yml` („App-Release“):

1. **test** – `flutter analyze` (app/) und `flutter test` (tests/app/), Flutter 3.47.9.
2. **build** – Keystore aus Secret dekodieren, `flutter build apk --release --split-per-abi`, Signatur mit `apksigner` prüfen (Abbruch bei Debug-Schlüssel), APKs als `dictula-<version>-<abi>.apk` plus `SHA256SUMS.txt` als Actions-Artefakt hochladen.
3. **Release** – nur bei einem Tag `v*`: GitHub-Release mit allen APKs und automatisch erzeugten Release-Notes.

Auslöser:

- **Tag pushen** → Release. Versionsname = Tag ohne `v` (Tag `v0.2.0` → `0.2.0`), Versionscode = Lauf-Nummer des Workflows (steigt immer, Android-Updates funktionieren).
  ```powershell
  git tag v0.2.0; git push origin v0.2.0
  ```
- **Release in GitHub anlegen** (Releases → Draft a new release, neuer Tag `v…` auf `main`, veröffentlichen, oder per API) → erzeugt den Tag, der Workflow läuft wie oben und hängt die APKs an das vorhandene Release an. Weg für Umgebungen, die keine Tags pushen dürfen (z. B. Cloud-Sessions).
- **Manuell** (Actions → App-Release → Run workflow) → nur Artefakt, kein Release; Versionsname `<pubspec-Version>-dev`.

Fürs Handy reicht meist `dictula-<version>-arm64-v8a.apk`.

## Signatur

`app/android/app/build.gradle.kts` liest den Release-Schlüssel in dieser Reihenfolge:

1. Umgebungsvariablen `DICTULA_KEYSTORE_FILE`, `DICTULA_KEYSTORE_PASSWORD`, `DICTULA_KEY_ALIAS`, `DICTULA_KEY_PASSWORD` (CI),
2. `app/android/key.properties` mit `storeFile`, `storePassword`, `keyAlias`, `keyPassword` (lokal, per `.gitignore` ausgeschlossen),
3. sonst Debug-Schlüssel (lokale Release-Builds ohne Schlüssel funktionieren weiter).

Wechselt die Signatur (Debug → Release), muss die App einmal deinstalliert werden, bevor das neue APK installiert werden kann (Aufnahmen und Einstellungen der App gehen dabei verloren; Cloud-Zugang neu eintragen).

## Einmalige Einrichtung (Nutzer)

1. Keystore erzeugen (nie committen, sicher aufbewahren – ohne ihn keine Updates mehr):
   ```powershell
   keytool -genkeypair -v -keystore dictula-release.jks -alias dictula -keyalg RSA -keysize 4096 -validity 10000
   ```
2. Base64 für das Secret:
   ```powershell
   [Convert]::ToBase64String([IO.File]::ReadAllBytes("dictula-release.jks")) | Set-Clipboard
   ```
3. GitHub → Settings → Secrets and variables → Actions → *New repository secret*:

   | Secret | Inhalt |
   |---|---|
   | `ANDROID_KEYSTORE_BASE64` | Base64 aus Schritt 2 |
   | `ANDROID_KEYSTORE_PASSWORD` | Keystore-Passwort |
   | `ANDROID_KEY_ALIAS` | `dictula` |
   | `ANDROID_KEY_PASSWORD` | Schlüssel-Passwort (bei PKCS12 gleich dem Keystore-Passwort) |

Fehlt ein Secret, bricht der Build mit einer Meldung ab, statt unsigniert zu bauen.
