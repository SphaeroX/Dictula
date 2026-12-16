# Task_24: Sync per Knopf am Gerät bei geschlossener App

> Wann lesen: bevor du den Hintergrund-Sync (`app/lib/wake/`, `app/lib/pipeline/`, die Kotlin-Klassen unter `app/android/…/dictula/`) oder die Android-Berechtigungen der App änderst.

Stand 2026-12-16. Ziel: Ein Kurzklick am Gerät genügt. Das Handy (Pixel, Android 16 oder neuer) startet die App auch dann, wenn sie weggewischt oder ihr Prozess beendet wurde, verbindet sich, holt die Aufnahmen, transkribiert, lässt den Assistenten laufen, lädt hoch und hört danach auf. Die Firmware bleibt unverändert.

Kennzeichnung der Aussagen:

- **[D]** in der Android-Dokumentation nachgelesen (abgerufen am 2026-12-16, Quellen in Abschnitt 9).
- **[Q]** im AOSP-Quelltext nachgelesen (Zweig `android16-release`).
- **[L]** lokal im Repo oder im Pub-Cache geprüft.
- **[A]** Annahme oder Schlussfolgerung, am Handy zu bestätigen.

## 1. Ausgangslage im Repo [L]

- **Gerät:** Nach einem Kurzklick advertised es 60 s, ebenso 60 s nach jedem gespeicherten Segment und nach dem automatischen Abschluss einer Notiz (`docs/protocol.md`). Advertising-Intervall 200–250 ms (`firmware/main/ble.c:173`). Die Adresse kommt aus `ble_hs_id_infer_auto(0, …)`, beim ESP32 also die feste öffentliche Adresse, keine wechselnde. Die Service-UUID `d1c70001-7c3e-4b9a-9a52-6469637461a1` steht im Advertising.
- **App:** Flutter 3.47.9, `compileSdk` 36, `targetSdk` 36, `minSdk` 24 (Flutter-Standard, `FlutterExtension.kt`). `universal_ble` 3.4.2, `flutter_foreground_task` 11.0.3.
- **Gekoppeltes Gerät:** Die App merkt sich die BLE-Adresse in SharedPreferences (`device.id`), die Schlüssel hält Android (Bonding).
- **Kette heute:** `DeviceConnection` versucht alle 15 s zu verbinden. `SyncController._onConnection` startet bei jeder neuen Verbindung `syncNow(closeNote: false)`. Der Rest hängt am Widget `_DictulaAppState` in `app/lib/app.dart`: `_afterSync` (Sync fertig → `transcription.run()`), `_afterTranscription` (Warteschlange leer → `_assistThenUpload()`), `_startPipeline` (beim Start: Transkription → Assistent → Upload). Ohne Activity gibt es dieses Widget nicht, also auch keine Kette.
- **Foreground Service:** `ForegroundServiceGuard` startet den Service des Plugins (Typ `connectedDevice`) ohne Dart-Callback. Er hält nur den Prozess am Leben, die Arbeit läuft im Haupt-Isolate. `transcription.run()`, `assistant.run()` und `upload.run()` hängen sich an einen laufenden Durchgang an, statt doppelt zu starten.
- **Kotlin:** `MainActivity.configureFlutterEngine` registriert den Kanal `de.dictula/opus` (Opus → PCM für die Spracherkennung). Er existiert nur in der Engine der Activity.

## 2. Die zwei Verfahren

### 2.1 CompanionDeviceManager (CDM), Beobachtung der Anwesenheit

- Die App ordnet sich das Gerät einmalig über einen Systemdialog zu (`CompanionDeviceManager.associate`). Danach meldet sie `startObservingDevicePresence(ObservingDevicePresenceRequest)` an. Die Variante mit Adress-String ist seit API 36 veraltet. [D]
- Das System scannt selbst nach der Adresse des Geräts, „when Bluetooth is ON or Bluetooth scanning is ON“. Bei einem Treffer bindet es den `CompanionDeviceService` der App und ruft `onDevicePresenceEvent` mit `EVENT_BLE_APPEARED`. Zur alten Variante steht ausdrücklich: „The app doesn't need to remain running in order to receive its callbacks.“ [D]
- Die Bindung hebt die Priorität des Prozesses. Sie endet „shortly“ nach `EVENT_BLE_DISAPPEARED`. [D]
- Der Scan im System: `SCAN_MODE_LOW_POWER`, Filter auf die MAC-Adresse, Rückruf `FIRST_MATCH | MATCH_LOST`. [Q, `BleDeviceProcessor`]
- Wechselnde Adressen gehen nur mit Bonding. Dictula hat eine feste Adresse, das Thema entfällt. [D, L]
- Stirbt der Prozess, während das Gerät sichtbar ist, plant das System ein erneutes Binden (`onBinderDied` → `scheduleRebinding`). [Q, `DevicePresenceProcessor`]
- Ist das Handy seit dem Neustart noch nicht entsperrt, werden Ereignisse gesammelt und nach dem Entsperren zugestellt (`sendDevicePresenceEventOnUnlocked`). [Q]
- Zuordnungen und die Beobachtung überleben einen Neustart, die App muss dafür nicht gestartet werden. [A, aus dem Aufbau des Dienstes abgeleitet: Initialisierung bei `PHASE_BOOT_COMPLETED`, Filter aus den gespeicherten Zuordnungen mit `isNotifyOnDeviceNearby`]

### 2.2 BLE-Scan mit PendingIntent

- `BluetoothLeScanner.startScan(filters, settings, PendingIntent)` ist für genau den Fall gedacht, dass der Prozess nicht läuft: „Use this method of scanning if your process is not always running and it should be started when scan results are available.“ Braucht `BLUETOOTH_SCAN`, mit `neverForLocation` ohne Standort. [D]
- Filter auf die Service-UUID ist möglich. Ein Filter auf eine Adresse, die nicht öffentlich ist, bräuchte `BLUETOOTH_PRIVILEGED`. [D]
- **Kein Foreground Service aus dem Empfänger.** In der aktuellen Liste der Ausnahmen für den Start aus dem Hintergrund steht kein Bluetooth-Ereignis. Der Start würde mit `ForegroundServiceStartNotAllowedException` scheitern, außer der Nutzer schaltet die Akku-Optimierung für die App ab. [D]
- Die Anmeldung liegt im Bluetooth-Stack. Nach einem Neustart oder nach Bluetooth aus/an muss die App sie erneuern (eigener `BOOT_COMPLETED`-Empfänger). Nach „Beenden erzwingen“ ist sie weg, bis der Nutzer die App öffnet. [A, bekanntes Verhalten, nicht neu belegt]
- Lang laufende Scans stuft der Stack nach einer Zeitgrenze herab (gefilterte auf `LOW_POWER`), Scans mit `CALLBACK_TYPE_FIRST_MATCH` sind davon ausgenommen. [Q, `ScanManager`]

### 2.3 Vergleich

| Frage | CDM-Anwesenheit | PendingIntent-Scan |
|---|---|---|
| Weckt beendeten Prozess | ja, System bindet den Dienst [D] | ja, per Broadcast [D] |
| Foreground Service aus dem Hintergrund | erlaubt mit Zuordnung und `REQUEST_COMPANION_START_FOREGROUND_SERVICES_FROM_BACKGROUND` [D] | nicht erlaubt, nur mit abgeschalteter Akku-Optimierung [D] |
| Nach Neustart | läuft weiter, Zustellung nach dem Entsperren [Q/A] | App muss neu anmelden [A] |
| Nach Wegwischen | funktioniert [D/A] | funktioniert [A] |
| Nach „Beenden erzwingen“ | voraussichtlich erst nach dem nächsten Öffnen der App [A] | erst nach dem nächsten Öffnen der App [A] |
| Systemdialog | einmalig „Gerät zuordnen“ | keiner |
| Standort | nicht nötig; Standortdienste müssen nur für den Zuordnungsdialog an sein [D] | nicht nötig mit `neverForLocation` [D] |
| Eigener Code für den Scan | keiner | Empfänger, Neuanmeldung, Fehlerfälle |

Der PendingIntent-Scan scheitert an der Frage, die der Task ausdrücklich stellt: Der Foreground Service darf aus diesem Weckereignis nicht starten. Ohne ihn hätte die Kette nur die wenigen Sekunden eines Broadcast-Empfängers, die Transkription dauert aber Minuten.

## 3. Latenz, Doze, Drosselung

Scan-Parameter des Bluetooth-Stacks [Q, `ScanManager`]:

| Zustand | Modus | Fenster / Intervall |
|---|---|---|
| Bildschirm an | `LOW_POWER` | 140 ms / 1400 ms |
| Bildschirm aus, gefilterter Scan | `SCREEN_OFF` | 512 ms / 10 240 ms |

- Ungefilterte Scans stoppen bei ausgeschaltetem Bildschirm, gefilterte laufen weiter. Der CDM-Scan ist gefiltert. [Q, D]
- **Schätzung Klick → Weckereignis [A]:** Das Gerät sendet alle 200–250 ms. Bildschirm an: Ein Fenster von 140 ms trifft mit rund 60 % ein Paket, im Mittel 2–3 s, selten über 6 s. Bildschirm aus: Im Fenster von 512 ms liegen immer mindestens zwei Pakete, also spätestens nach rund 10 s, im Mittel 5 s.
- **Schätzung Klick → Sync-Beginn [A]:** dazu Prozessstart mit Flutter-Engine (1–3 s) und Verbindungsaufbau mit Verschlüsselung und MTU (1–2 s). Erwartet 4–8 s bei eingeschaltetem, 6–15 s bei ausgeschaltetem Bildschirm. Das 60-s-Fenster reicht.
- **Verschwinden:** Sobald die App verbunden ist, advertised das Gerät nicht mehr. Der Stack meldet „verloren“ nach 10 s (`onLost`-Timeout 10 000 ms), der CDM-Dienst löst die Bindung dann ohne weitere Wartezeit. [Q] Folge: Der Foreground Service muss in den ersten Sekunden nach dem Weckereignis laufen, die Bindung allein trägt die Kette nicht.
- **Doze / App-Standby:** Der Scan läuft im System, nicht in der App, Standby-Buckets der App bremsen ihn nicht. [A] Ein laufender Foreground Service behält CPU und Netz auch im Doze. [A] `REQUEST_COMPANION_RUN_IN_BACKGROUND` nimmt die App zusätzlich von der Akku-Optimierung aus („excluded from battery optimizations“). [D] Ein Erfahrungsbericht zu Android 16 beschreibt, dass Companion-Apps ohne solche Ausnahme mit der Zeit zurückgestuft werden (Garmin-Forum, Abschnitt 9). Deshalb wird die Berechtigung empfohlen.
- **Mehrfaches Wecken:** `EVENT_BLE_APPEARED` kommt einmal je Sichtbarkeitsfenster. Das Gerät advertised auch nach jeder Aufnahme, die Kette startet dann ebenfalls. Das ist gewollt (Aufnahmen kommen sofort aufs Handy) und entspricht dem Verhalten bei geöffneter App.

## 4. Foreground Service aus dem Hintergrund

- Ab Android 12 darf eine App im Hintergrund keinen Foreground Service starten. Ausnahme unter anderem: „Your app uses the Companion Device Manager and declares the `REQUEST_COMPANION_START_FOREGROUND_SERVICES_FROM_BACKGROUND` permission or the `REQUEST_COMPANION_RUN_IN_BACKGROUND` permission. Whenever possible, use `REQUEST_COMPANION_START_FOREGROUND_SERVICES_FROM_BACKGROUND`.“ [D]
- Typ `connectedDevice` (Pflicht seit Android 14) braucht `FOREGROUND_SERVICE_CONNECTED_DEVICE` und eine erteilte Bluetooth-Berechtigung. Beides ist vorhanden, der Service läuft heute schon am Pixel. [L] Die Sperre für Berechtigungen „nur während der Nutzung“ (Kamera, Mikrofon, Standort) betrifft diesen Typ nicht. [D]
- Die Zeitgrenze von Android 15 gilt für `dataSync` und `mediaProcessing`, nicht für `connectedDevice`. [A, aus der Doku bekannt, nicht neu abgerufen]
- `POST_NOTIFICATIONS` ist erteilt, wenn der Nutzer die App einmal geöffnet und zugestimmt hat. Ohne Zustimmung startet der Service trotzdem, nur ohne sichtbare Benachrichtigung. [A]
- Eine dauerhafte Benachrichtigung ist nicht nötig: Die Beobachtung macht das System. Die Benachrichtigung „Aufnahmen werden synchronisiert bzw. transkribiert“ steht nur, solange die Kette läuft.

## 5. Dart ohne Activity ausführen

| Variante | Bewertung |
|---|---|
| **A: `flutter_foreground_task` mit `TaskHandler`** (zweites Isolate in der Engine des Plugins) | Verworfen. Zwei Isolates mit je eigenen Controllern: doppelter Sync, wenn die Activity dazukommt. `universal_ble` verwaltet GATT-Verbindungen je Engine (README zu `closeGattOnDetach`). Der Kanal `de.dictula/opus` fehlt in der zweiten Engine. Der Start von Kotlin aus ginge nur über interne Einstellungen des Plugins. [L] |
| **B: eigener Kotlin-Service mit eigener Engine und eigenem Dart-Einstiegspunkt** | Möglich, löst aber das Doppel-Problem nicht: Öffnet der Nutzer die App während der Kette, laufen wieder zwei Isolates. |
| **C: eine gemeinsame Engine je Prozess** (empfohlen) | Ein `EngineHolder` erzeugt die `FlutterEngine` beim ersten Bedarf, führt das normale `main()` aus und legt sie in den `FlutterEngineCache`. Die `MainActivity` liefert diese Engine über `provideFlutterEngine` und zerstört sie beim Schließen nicht. Der CDM-Dienst nutzt dieselbe Engine. Es gibt genau ein Isolate, einen Satz Controller, eine BLE-Verbindung. |

Folgen von Variante C für die App:

- `main()` läuft auch ohne Oberfläche. Die Kette darf deshalb nicht mehr im Widget hängen. Sie wandert aus `_DictulaAppState` in eine reine Dart-Klasse `Pipeline` (`app/lib/pipeline/pipeline.dart`), die `main()` erzeugt und an `DictulaApp` übergibt. Das ist zugleich die testbare Naht.
- `runApp` wird weiter aufgerufen. Ob Flutter ohne angehängte Activity Widgets aufbaut, spielt dann keine Rolle mehr. [A]
- Der Kanal `de.dictula/opus` zieht von `MainActivity.configureFlutterEngine` in den `EngineHolder` (Antwort über einen Handler des Haupt-Threads statt `runOnUiThread`).
- `flutter_foreground_task` bleibt, wie es ist: `startService` nutzt nur den Application-Context und braucht keine Activity. [L, `ForegroundServiceManager.start`] Die Abfrage der Benachrichtigungs-Berechtigung in `ForegroundServiceGuard.start()` braucht dagegen eine Activity. Ohne Activity würde sie eine Ausnahme werfen, und der umgebende `try`-Block würde den Start des Service überspringen. Sie darf nur noch laufen, wenn eine Activity angehängt ist.
- `UniversalBle.hasPermissions()` und die Verbindung funktionieren ohne Activity, wenn die Berechtigungen schon erteilt sind. [L, README „Background Scanning“]

## 6. Empfehlung und Entwurf

**Verfahren: CDM-Anwesenheit (2.1) mit gemeinsamer Engine (5 C) und dem vorhandenen Foreground Service.** Unterstützt ab Android 16 (API 36, neue Schnittstelle mit `ObservingDevicePresenceRequest` und `onDevicePresenceEvent`). Auf älteren Geräten bleibt der Schalter ausgeblendet; das einzige Testgerät ist das Pixel.

### 6.1 Ablauf

1. Nutzer schaltet „Automatisch synchronisieren, wenn das Gerät sichtbar wird“ ein. Die App bittet um einen Kurzklick am Gerät und ruft `associate` mit `BluetoothLeDeviceFilter` (ScanFilter auf die gespeicherte Adresse, `setSingleDevice(true)`). Der Systemdialog zeigt nur dieses eine Gerät. Findet das System es nicht innerhalb von 20 s, endet der Dialog (`RESULT_DISCOVERY_TIMEOUT`). [D] Das bestehende Bonding bleibt unberührt.
2. Nach der Zustimmung: `startObservingDevicePresence` mit der Zuordnungs-ID. Schalter aus oder „Kopplung löschen“: `stopObservingDevicePresence` und `disassociate`.
3. Kurzklick am Gerät → System bindet `DictulaCompanionService` → `EVENT_BLE_APPEARED` → `EngineHolder.ensure()` → Kanal `de.dictula/wake` meldet `deviceAppeared` an Dart.
4. Dart (`WakeCoordinator`): Einstellung prüfen, verbinden (bis zu 3 Versuche in rund 45 s), Sync (`closeNote: false`, wie der Auto-Sync), dann Transkription, Assistent, Upload über die `Pipeline`. Der Foreground Service startet wie bisher über den `BackgroundGuard`.
5. Ende: Ohne sichtbare Oberfläche trennt Dart die Verbindung, hält den Wiederholungs-Timer an und meldet `done`. Kotlin zerstört die Engine, wenn keine Activity angehängt ist. Der Prozess darf danach vom System beendet werden.

### 6.2 Kotlin (`app/android/app/src/main/kotlin/de/dictula/dictula/`)

- `EngineHolder` (object): `ensure(context)`, Registrierung von `de.dictula/opus` und `de.dictula/wake`, `release()`; merkt sich, ob eine Activity angehängt ist.
- `MainActivity`: `provideFlutterEngine` liefert die Engine des Holders; nimmt das Ergebnis des Zuordnungsdialogs entgegen.
- `DictulaCompanionService : CompanionDeviceService`: nur `onDevicePresenceEvent`; bei `EVENT_BLE_APPEARED` Engine sicherstellen und Ereignis weiterreichen.
- Kanal `de.dictula/wake` (MethodChannel, beide Richtungen):
  - Dart → Kotlin: `isSupported`, `isObserving`, `enable(address)` (Zuordnung und Beobachtung, Ergebnis `ok` / `rejected` / `notFound`), `disable`, `takePendingWake` (Ereignis, das vor dem Start von Dart kam), `done`.
  - Kotlin → Dart: `deviceAppeared`.

### 6.3 Dart

- `app/lib/pipeline/pipeline.dart` – `Pipeline(sync, transcription, assistant, upload)`: übernimmt `_afterSync`, `_afterTranscription`, `_assistThenUpload`, `_startPipeline` unverändert im Verhalten; zusätzlich `Future<void> runAfterSync()` (Transkription → Assistent → Upload, kehrt zurück, wenn alles fertig ist).
- `app/lib/wake/wake_source.dart` – Schnittstelle `WakeSource` (`events`, `supported`, `enable(deviceId)`, `disable()`), echte Fassung `ChannelWakeSource`, in Tests `FakeWakeSource`.
- `app/lib/wake/auto_sync_settings.dart` – `AutoSyncSettings` (SharedPreferences `auto_sync`, Standard aus).
- `app/lib/wake/wake_coordinator.dart` – `WakeCoordinator(source, settings, connection, sync, pipeline, uiVisible, onDone)`: die Logik „Weckereignis → Kette“.
- `DeviceConnection`: neue Methode `suspend()` (trennen, Timer anhalten, Zustand `disconnected`); `connect()` nimmt die Arbeit wieder auf.
- Oberfläche: `SwitchListTile` in „Gerät & Energie“ (Karte ENERGIE) mit dem Hinweis „Das Handy sucht dafür dauerhaft stromsparend nach dem Gerät. Der Mehrverbrauch ist gering.“ `SwitchListTile` ist im abgenommenen Design vorhanden (`docs/design.md`, Zeile Switch); der neue Eintrag muss dort nachgetragen werden.

### 6.4 Akku

- **Handy:** Ein gefilterter Scan mit 10 % (Bildschirm an) bzw. 5 % Tastverhältnis (Bildschirm aus), im Controller gefiltert. Der Mehrverbrauch ist klein, aber dauerhaft, solange der Schalter an ist. [A] Beziffern lässt er sich nur am Handy (Einstellungen → Akku nach einem Tag).
- **Gerät:** unverändert, es advertised wie bisher.

### 6.5 Fehlerfälle

| Fall | Verhalten |
|---|---|
| Fenster verpasst (Handy außer Reichweite, Bluetooth aus) | kein Ereignis; nächster Klick oder Öffnen der App holt nach |
| Verbindung scheitert trotz Ereignis | 3 Versuche, dann Ende ohne Sync; offene Transkriptionen und Uploads laufen trotzdem |
| Zweites Ereignis während der Kette | wird ignoriert |
| Nutzer öffnet die App während der Kette | gleiche Engine, Oberfläche zeigt den laufenden Sync; am Ende wird nicht getrennt |
| Nutzer lehnt den Systemdialog ab oder das Gerät wird nicht gefunden | Schalter bleibt aus, Hinweis in der Oberfläche |
| Prozess wird mitten in der Kette beendet | Sync ist fortsetzbar (`.part`, COMMIT je Segment), Transkription und Upload haben Warteschlangen in Dateien; der nächste Lauf macht weiter |
| Modell für Spracherkennung fehlt | Kette endet nach dem Sync; kein Download im Hintergrund |
| „Beenden erzwingen“ | voraussichtlich kein Wecken, bis die App wieder geöffnet wird [A] |
| Kopplung gelöscht | Beobachtung und Zuordnung werden mit entfernt |

### 6.6 Dart-Tests (zuerst schreiben, alle mit Fake-Ereignis)

`tests/app/test/wake/wake_coordinator_test.dart` (mit `FakeCentral`/`FakeDevice`, `FakeWakeSource`, zählendem `BackgroundGuard`):

1. Einstellung aus: Weckereignis löst nichts aus (kein Verbindungsversuch, kein Sync, Guard nie gestartet).
2. Einstellung an: Weckereignis verbindet und startet genau einen Sync mit `closeNote: false`.
3. Reihenfolge nach dem Sync: Transkription, dann Assistent, dann Upload.
4. Ohne Assistent: Upload folgt direkt auf die Transkription.
5. Nach der Kette ohne sichtbare Oberfläche: Verbindung getrennt, kein Wiederholungs-Timer, `onDone` genau einmal, Guard-Starts und -Stopps ausgeglichen.
6. Mit sichtbarer Oberfläche: Kette läuft, danach bleibt die Verbindung bestehen und `onDone` wird nicht gerufen.
7. Gerät nicht erreichbar: höchstens 3 Versuche, kein Sync, offene Transkriptionen und Uploads laufen, danach `onDone`.
8. Zweites Weckereignis während der Kette: kein zweiter Lauf.
9. Kein gekoppeltes Gerät: nichts passiert, `onDone`.
10. Sync bricht ab (Trennung nach n READs): Kette läuft für vorhandene Aufnahmen weiter und endet sauber.
11. Vor dem Start gepuffertes Ereignis (`takePendingWake`) wird wie ein normales behandelt.

`tests/app/test/pipeline/pipeline_test.dart`:

12. Abgeschlossener Sync startet die Transkription (bisheriges Verhalten von `app.dart`).
13. Leere Warteschlange nach der Transkription startet Assistent, dann Upload.
14. Start: Transkription → Assistent → Upload.

`tests/app/test/wake/auto_sync_settings_test.dart` und `tests/app/test/ui/device_settings_screen_test.dart`:

15. Standard aus; Einschalten ruft `WakeSource.enable(deviceId)`, bei `rejected` oder `notFound` bleibt der Schalter aus.
16. Ausschalten und „Kopplung löschen“ rufen `disable()`.
17. Schalter und Akku-Hinweis sind sichtbar; ohne Unterstützung (`supported == false`) fehlt der Schalter.

`tests/app/test/android/manifest_test.dart`:

18. Manifest enthält die drei Companion-Berechtigungen, `uses-feature` und den Dienst mit `BIND_COMPANION_DEVICE_SERVICE`.

Die bestehenden Widget-Tests (`app_test.dart` und andere) bleiben unverändert und müssen grün bleiben.

## 7. Tests am Handy (Nutzer)

Vorbereitung: Schalter einschalten, Systemdialog bestätigen, eine kurze Aufnahme machen. Jeweils Zeit vom Klick bis zur Benachrichtigung „Aufnahmen werden synchronisiert“ stoppen und prüfen, ob die Notiz danach transkribiert und hochgeladen ist.

| Nr. | Zustand | Erwartung |
|---|---|---|
| 1 | App offen im Vordergrund | Sync in wenigen Sekunden (schneller als bisher, kein Warten auf den 15-s-Takt) |
| 2 | App im Hintergrund, Bildschirm an | Sync in unter 10 s |
| 3 | App weggewischt, Bildschirm an | Sync in unter 10 s, Benachrichtigung verschwindet am Ende |
| 4 | App weggewischt, Bildschirm aus und gesperrt | Sync in unter 20 s |
| 5 | Handy 30 min unbewegt (Doze), dann Klick | Sync startet; Upload gelingt |
| 6 | Nach Neustart des Handys, entsperrt, App nicht geöffnet | Sync startet |
| 7 | Nach Neustart, noch nicht entsperrt | nichts; nach dem Entsperren und einem neuen Klick startet der Sync |
| 8 | Nach „Beenden erzwingen“ | vermutlich nichts, bis die App geöffnet wird; Ergebnis notieren |
| 9 | Bluetooth aus und wieder an, dann Klick | Sync startet |
| 10 | App während der Kette öffnen | Oberfläche zeigt den laufenden Sync, kein zweiter Lauf |
| 11 | Schalter aus, Klick | nichts passiert |
| 12 | Nach einem Tag | Akku-Anteil der App in den Android-Einstellungen notieren |

## 8. Offene Risiken

- **Verhalten nach „Beenden erzwingen“ und nach Neustart** ist aus Doku und Quelltext nur abgeleitet, nicht belegt (Tests 6–8).
- **Latenz bei ausgeschaltetem Bildschirm** ist eine Rechnung aus den Scan-Parametern. Pixel-Geräte können eigene Werte setzen (Test 4).
- **Pixel mit Android 17:** Geprüft wurde der Stand `android16-release`. Neuere Verhaltensänderungen wurden nicht gefunden, aber auch nicht gezielt ausgeschlossen.
- **Gemeinsame Engine:** `provideFlutterEngine` mit einer Engine, deren `main()` schon lief, ist ein dokumentierter Weg (Engine-Cache), in diesem Projekt aber neu. Zu prüfen: Start der Oberfläche auf einer bereits laufenden Engine, Zerstören der Engine nach `done`, Plugins ohne Activity (`flutter_foreground_task`, `universal_ble`, `sherpa_onnx`, `llamadart`).
- **Speicher:** Spracherkennung (670 MB Modell) und Sprachmodell laufen dann in einem Hintergrundprozess. Der Foreground Service schützt ihn, garantiert ist das bei knappem Speicher nicht.
- **Ausweg**, falls CDM am Pixel nicht zuverlässig weckt: PendingIntent-Scan plus abgeschaltete Akku-Optimierung. Das wäre ein neuer Vorschlag mit eigener Freigabe.

## 9. Quellen

- Companion-Geräte koppeln, „Keep companion apps awake“: https://developer.android.com/develop/connectivity/bluetooth/companion-device-pairing
- `CompanionDeviceManager` (associate, startObservingDevicePresence, Ergebniscodes): https://developer.android.com/reference/android/companion/CompanionDeviceManager
- `CompanionDeviceService` (Bindung, Manifest-Eintrag): https://developer.android.com/reference/android/companion/CompanionDeviceService
- `DevicePresenceEvent`: https://developer.android.com/reference/android/companion/DevicePresenceEvent
- Foreground Service aus dem Hintergrund, Liste der Ausnahmen: https://developer.android.com/develop/background-work/services/fgs/restrictions-bg-start
- `BluetoothLeScanner.startScan(…, PendingIntent)`: https://developer.android.com/reference/android/bluetooth/le/BluetoothLeScanner
- AOSP `BleDeviceProcessor.java` (Scan-Einstellungen des CDM): https://android.googlesource.com/platform/frameworks/base/+/refs/heads/android16-release/services/companion/java/com/android/server/companion/devicepresence/BleDeviceProcessor.java
- AOSP `DevicePresenceProcessor.java` (Binden, Lösen, gesperrtes Gerät, Prozess-Tod): https://android.googlesource.com/platform/frameworks/base/+/refs/heads/android16-release/services/companion/java/com/android/server/companion/devicepresence/DevicePresenceProcessor.java
- AOSP `CompanionDeviceManagerService.java` (Start, Paket-Ereignisse): https://android.googlesource.com/platform/frameworks/base/+/refs/heads/android16-release/services/companion/java/com/android/server/companion/CompanionDeviceManagerService.java
- AOSP Bluetooth `ScanManager.java` (Scan-Fenster, Bildschirm aus, Zeitgrenze, onFound/onLost): https://android.googlesource.com/platform/packages/modules/Bluetooth/+/refs/heads/android16-release/android/app/src/com/android/bluetooth/le_scan/ScanManager.java
- Erfahrungsbericht Android 16, Companion-App wird ohne Ausnahme zurückgestuft: https://forums.garmin.com/apps-software/mobile-apps-web/f/garmin-connect-mobile-andriod/438059/bug-garmin-connect-never-calls-companiondevicemanager-notifydeviceappeared-causes-ble-bond-loss-on-android-16
- Lokal: `flutter_foreground_task` 11.0.3 (`ForegroundServiceManager.kt`, `MethodCallHandlerImpl.kt`) und `universal_ble` 3.4.2 (README, `PermissionHandler.kt`) im Pub-Cache; `FlutterExtension.kt` im Flutter-SDK 3.47.9.

## Zur Freigabe

**Verfahren:** Android beobachtet das Gerät über den CompanionDeviceManager und weckt die App bei einem Kurzklick. Die App startet ihren vorhandenen Foreground Service (Typ `connectedDevice`), führt Sync, Transkription, Assistent und Upload aus und beendet sich danach. Eine gemeinsame Flutter-Engine für Oberfläche und Hintergrund. Nur ab Android 16. Keine neuen Pakete, keine Firmware-Änderung.

**Neue Einträge im Manifest:**

- `<uses-feature android:name="android.software.companion_device_setup" />`
- `android.permission.REQUEST_OBSERVE_COMPANION_DEVICE_PRESENCE` (nötig)
- `android.permission.REQUEST_COMPANION_START_FOREGROUND_SERVICES_FROM_BACKGROUND` (nötig)
- `android.permission.REQUEST_COMPANION_RUN_IN_BACKGROUND` (empfohlen: nimmt die App von der Akku-Optimierung aus, damit die Kette auch im Doze durchläuft; kann entfallen, wenn Test 5 ohne sie besteht)
- Dienst `DictulaCompanionService` mit `android:permission="android.permission.BIND_COMPANION_DEVICE_SERVICE"` und Intent-Filter `android.companion.CompanionDeviceService`

Alle drei Berechtigungen werden bei der Installation erteilt, ohne eigene Abfrage. [A, Schutzstufe „normal“]

**Nicht nötig:** Standort, Standort im Hintergrund, `RECEIVE_BOOT_COMPLETED`, `REQUEST_IGNORE_BATTERY_OPTIMIZATIONS`, `REQUEST_COMPANION_USE_DATA_IN_BACKGROUND`. Vorhanden bleiben `BLUETOOTH_SCAN` (`neverForLocation`), `BLUETOOTH_CONNECT`, `FOREGROUND_SERVICE`, `FOREGROUND_SERVICE_CONNECTED_DEVICE`, `POST_NOTIFICATIONS`.

**Was der Nutzer sieht:**

- Einmalig beim Einschalten des Schalters: den Systemdialog von Android, der fragt, ob Dictula auf das Gerät „Dictula-XXXX“ zugreifen darf. Dafür muss das Gerät sichtbar sein (Kurzklick), und die Standortdienste des Handys müssen eingeschaltet sein.
- Danach in den Android-Einstellungen der App einen Eintrag unter den verbundenen Geräten.
- Während der Kette die bekannte Benachrichtigung „Aufnahmen werden synchronisiert bzw. transkribiert“. Keine dauerhafte Benachrichtigung.
