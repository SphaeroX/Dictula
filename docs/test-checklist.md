# Prüfliste für die Tests am echten Gerät und Handy

> Wann lesen: wenn du (Nutzer) Gerät und App selbst ausprobierst, oder wenn ein Agent wissen will, welche Hardware-Prüfungen noch offen sind. Alles, was ohne Hände, Ohren oder Handy ging, ist automatisch getestet (ctest, pytest, flutter test) und am Gerät über USB geprüft (Notizen in `Roadmap/Archiv/`).

Ergebnisse bitte kurz notieren (z. B. in einer Nachricht an den Agenten); er trägt sie in die Tasks ein. Befehle im Repo-Ordner in PowerShell; das Gerät hängt an COM5.

## 0. Vorbereitung

1. **Windows-Bluetooth zurücksetzen:** Bluetooth am PC aus- und wieder einschalten (oder PC neu starten). Der PC koppelte nach dem Test „Kopplung löschen“ nicht mehr neu – ein Windows-Problem, die Firmware ist nicht betroffen (Task_16).
2. **App aufs Handy:** USB-Debugging am Handy an, Handy per USB anschließen, dann:
   ```powershell
   cd app; flutter build apk --release --split-per-abi --target-platform android-arm64; adb install -r build\app\outputs\flutter-apk\app-arm64-v8a-release.apk
   ```
3. Gerät aufladen (USB). Firmware-Stand prüfen: `uv run dictula status --port COM5` → „Firmware-Build 15“.

## 1. Gerät allein (Tasks 03–11)

| # | Prüfung | So geht's | Erwartet |
|---|---|---|---|
| 1.1 | LEDs | Kurz drücken | grün kurz-lang-kurz (80/120/80 ms) |
| 1.2 | Aufnahme | 1 s halten, sprechen, loslassen, dann kurz drücken | während Halten grün flackernd, dann rot 1×/s; nach Loslassen kurz grün (60 ms, Notiz offen); nach dem Kurzklick grün 300 ms (Notiz abgeschlossen) |
| 1.3 | Zu kurz | Haltezeit kürzer als 1 s stellen (`uv run dictula config --port COM5 set hold_ms=500`), 0,7 s drücken | rot kurz-lang-kurz (verworfen); danach `set hold_ms=1000` |
| 1.4 | Hörprobe | `uv run dictula dump-pcm --port COM5 --seconds 10 --out probe.wav`, dabei sprechen, `probe.wav` anhören | Sprache verständlich, kein Brummen/Knacken |
| 1.5 | Links/Rechts | `uv run dictula dump-pcm --port COM5 --seconds 10 --stereo --out lr.wav`, nacheinander linkes und rechtes Mikro antippen | Antippen links im linken Kanal, rechts im rechten |
| 1.6 | Erstes Wort | Aufnahme mit sofortigem Sprechen beim Drücken, `uv run dictula pull --port COM5 --out recordings`, `.opus` abspielen | erstes Wort vollständig (Pre-Roll) |
| 1.7 | Wecken aus Light Sleep | Gerät vom PC trennen, 50× einzeln kurz drücken (je ein paar Sekunden Pause) | jedes Mal Status-Muster; danach an USB `uv run dictula console --port COM5 BATT --until BATT` → `sleeps` > 0 |
| 1.8 | 24-h-Standby | voll laden, 24 h ohne USB liegen lassen, dann eine Aufnahme | Gerät reagiert normal; Akkustand in der App ca. 97 % (geschätzt) |
| 1.9 | Tiefschlaf + Bewegung | `uv run dictula config --port COM5 set sleep_mode=DEEP_IMU`, abstecken, 60 s ruhig liegen lassen, hochnehmen, gleich drücken und halten | Aufnahme startet (~0,4 s Verzögerung nach dem Hochnehmen) |
| 1.10 | Fehl-Wakes | im Tiefschlaf-Modus einen Tag in Tasche/auf dem Tisch | wenig unnötiges Aufwachen; sonst Empfindlichkeit in der App auf „Niedrig“ |
| 1.11 | Dreifachklick | 3× kurz innerhalb 1,5 s drücken | grün blinkt alle 2 s für 2 min (Pairing-Fenster) |

Danach wieder `uv run dictula config --port COM5 set sleep_mode=LIGHT_BUTTON`, falls gewünscht.

### Notizen aus mehreren Abschnitten (Task_26)

| # | Prüfung | So geht's | Erwartet |
|---|---|---|---|
| 1.12 | Abschnitte anhängen | 3× nacheinander halten und sprechen (je ein paar Sekunden Pause), `uv run dictula status --port COM5` | nach jedem Loslassen kurz grün (60 ms); Status zeigt „Notiz offen“, Liste noch leer |
| 1.13 | Abschließen per Kurzklick | danach kurz drücken, `uv run dictula pull --port COM5 --out recordings` | grün 300 ms; eine `.opus` mit „3 Segmente“; beim Abspielen vor Abschnitt 2 und 3 je ein kurzer Piepton, Abschnitt 1 ohne |
| 1.14 | Automatisch abschließen | in der App „Notiz automatisch abschließen nach“ auf 1 min, einmal halten, Gerät abgesteckt liegen lassen, nach ~2 min die App öffnen | Notiz kommt ohne Klick in der App an (Gerät war nach dem Abschluss 60 s sichtbar) |
| 1.15 | Nur manuell abschließen | in der App den Schalter „Notiz automatisch abschließen“ ausschalten (ab Firmware-Build 15), einmal halten, Gerät abgesteckt 15 min liegen lassen, dann `uv run dictula status --port COM5` | Status zeigt weiter „Notiz offen“; erst ein Tipp oder „Synchronisieren“ schließt sie ab. Danach Schalter wieder an, falls gewünscht |
| 1.15 | App fügt zusammen | wie 1.12–1.13, aber mit der App synchronisieren | ein Eintrag in der Liste, Dauer = Summe, ein Transkript; Pieptöne an den Grenzen hörbar |
| 1.16 | Abschluss per Sync am Handy | 2× halten, **nicht** klicken, innerhalb von 60 s in der App „Synchronisieren“ tippen | die Notiz (2 Abschnitte) kommt sofort in der App an; der automatische Sync direkt nach jedem Abschnitt holt sie noch nicht |
| 1.17 | Gemächlicher Tipp | nach einem Abschnitt etwa eine halbe Sekunde drücken (länger als ein Kurzklick, kürzer als die Haltezeit) | grün 300 ms, Notiz abgeschlossen; auch ein Tipp direkt nach dem Loslassen schließt die Notiz inkl. des letzten Abschnitts |

## 2. App (Tasks 12–19)

| # | Prüfung | So geht's | Erwartet |
|---|---|---|---|
| 2.1 | Koppeln | App öffnen → „Gerät suchen“, am Gerät Dreifachklick, Dictula antippen, Android-Dialog bestätigen | „Gekoppelt … Uhrzeit wurde übertragen“; an USB zeigt `uv run dictula status --port COM5` „Uhr synchronisiert“ |
| 2.2 | Wiederverbinden | App schließen und neu öffnen, am Gerät kurz drücken | Pille „Dictula-xxxx · verbunden“ innerhalb von ~15 s |
| 2.3 | Sync | ein paar Aufnahmen machen (zusammen ruhig 10–30 min), App öffnen, kurz drücken | Aufnahmen erscheinen, Snackbar „N Aufnahmen synchronisiert“; Zahnrad → „Letzter Sync“ zeigt **KB/s** (bitte notieren; PC: ~50 KB/s) |
| 2.4 | Abbruch | während eines Syncs Bluetooth am Handy aus, wieder an, kurz drücken | Sync setzt fort, keine doppelten oder kaputten Aufnahmen |
| 2.5 | Hintergrund | Sync starten, Bildschirm sperren | Benachrichtigung „Aufnahmen werden synchronisiert …“, Sync läuft zu Ende |
| 2.6 | Wiedergabe | Aufnahme antippen, abspielen, Schieber, ±10 s | Ton korrekt, Springen funktioniert |
| 2.7 | Teilen / Löschen | Teilen-Symbol; „Löschen“ bestätigen (einmal verbunden, einmal mit Gerät außer Reichweite) | Teilen-Menü; Aufnahme verschwindet und kommt beim nächsten Sync nicht wieder |
| 2.8 | Spracherkennung | **Neues Release-APK installieren** (vorher fehlte die Internet-Berechtigung → „Laden fehlgeschlagen“). Zahnrad → „Spracherkennung“ → Modell laden (670 MB, WLAN, App im Vordergrund lassen), danach 5 echte Diktate. Schlägt es fehl, den Grund in Klammern notieren | Chip „Transkribiert“, Text im Detail; **Echtzeitfaktor** steht im Transkript (`realtime_factor` in der `.md`, z. B. über „Teilen“ ansehen) – bitte notieren, auch ob das Handy warm wird |
| 2.8a | Start ohne Gerät | Gerät schläft (nicht sichtbar), App starten | Aufnahmeliste erscheint sofort mit vorhandenen Aufnahmen, Pille „Verbinde …“/„Nicht verbunden“, kein langer schwarzer Bildschirm |
| 2.8b | Ordner & Auswahl | Zahnrad → „Ordner“ → zwei Ordner anlegen, einer mit „Anweisung an Claude“. Lange auf eine Aufnahme drücken, zwei weitere antippen → Teilen, dann In Ordner verschieben, dann Löschen | Teilen-Menü mit Audio und Transkripten. Die Chips filtern nach Ordner. Bereits hochgeladene Aufnahmen im Claude-Ordner erscheinen als `…_2.md` in der Inbox, und die Routine wendet die Anweisung an. |
| 2.8c | Modellwahl | Zahnrad → Spracherkennung → „Canary 180M Flash“ laden (198 MB) → „Verwenden“, eine Aufnahme machen und synchronisieren, danach zurück auf Parakeet | Neue Aufnahme wird mit Canary transkribiert (`model` in der `.md`). Echtzeitfaktor beider Modelle notieren. |
| 2.8d | KI-Assistent | Zahnrad → KI-Assistent → „Qwen3.5 2B“ laden (1,2 GB, WLAN). Ordner mit gutem „Wofür?“ anlegen, dann ein paar Diktate synchronisieren | Nach der Transkription haben die Diktate einen Titel und landen im passenden Ordner. Erst danach werden sie hochgeladen. Bitte notieren, wie lange es pro Notiz dauert und wie oft der Ordner stimmt. |
| 2.9 | Gerät & Energie | Zahnrad → „Gerät & Energie“: Haltezeit, Schlafmodus, Empfindlichkeit, Wachfenster ändern; Gerät neu starten (USB ab/an) | Werte bleiben erhalten |
| 2.10 | Akku ist voll | nach vollem Laden „Akku ist voll“ | Akku 100 % |
| 2.11 | Firmware-Update | Testbild `firmware\build_fw10\dictula.bin` (Build 13) und `firmware\build\dictula.bin` (Build 12) aufs Handy kopieren; Zahnrad → „Gerät & Energie“ → „Firmware-Update“ → „Datei wählen“ → Build 13, danach zurück auf Build 12 | Fortschritt mit KB/s, „Aktualisiert: Build 12 → 13“, danach „13 → 12“ (Fehlen die Dateien: `cd firmware; ..\tools\scripts\idf.ps1 -B build_fw10 -DDICTULA_FW_BUILD=13 build`) |
| 2.12 | Kopplung löschen | „Kopplung löschen“ bestätigen, danach wie 2.1 neu koppeln | Einrichtung startet, neu koppeln klappt |
| 2.13 | Sync per Kurzklick bei geschlossener App (Task_24, Android 16) | Neues APK installieren. „Gerät & Energie“ → Kurzklick am Gerät → „Automatisch synchronisieren“ einschalten → Android-Dialog bestätigen (Standortdienste an). Dann eine kurze Aufnahme machen und je Zeile prüfen; jeweils Zeit vom Klick bis zur Benachrichtigung „Aufnahmen werden synchronisiert“ stoppen | Dialog zeigt nur „Dictula-…“, Schalter bleibt an |
| 2.13a | App offen | Kurzklick | Sync in wenigen Sekunden |
| 2.13b | App weggewischt, Bildschirm an | App aus der Übersicht wischen, Kurzklick | Sync in unter 10 s, danach Transkript und Upload, Benachrichtigung verschwindet |
| 2.13c | Weggewischt, Bildschirm aus und gesperrt | Kurzklick | Sync in unter 20 s |
| 2.13d | Doze | Handy 30 min unbewegt liegen lassen, Kurzklick | Sync und Upload gelingen |
| 2.13e | Nach Neustart | Handy neu starten, entsperren, App nicht öffnen, Kurzklick | Sync startet. Vor dem Entsperren: nichts (erwartet) |
| 2.13f | Nach „Beenden erzwingen“ | App-Info → Beenden erzwingen, Kurzklick | vermutlich nichts, bis die App einmal geöffnet wird – Ergebnis notieren |
| 2.13g | App während der Kette öffnen | Kurzklick bei geschlossener App, sofort App öffnen | Liste zeigt den laufenden Sync, kein zweiter Lauf; App schließen danach normal |
| 2.13h | Schalter aus | Schalter aus, App wegwischen, Kurzklick | nichts passiert |
| 2.13i | Akku | nach einem Tag mit Schalter an | Akku-Anteil der App (Einstellungen → Akku) notieren |
| 2.14 | Rauschen entfernen (Task_28) | Einstellungen → Spracherkennung → „Rauschen vor dem Transkript entfernen“ einschalten | Modell (8,8 MB) lädt, Schalter bleibt an |
| 2.14a | Lärm | Dieselben Sätze im Lärm (Straße, Lüfter, Wind) einmal mit Schalter aus, einmal an aufnehmen, Transkripte vergleichen; `asr_seconds` im Frontmatter notieren | Transkript mit Schalter an gleich gut oder besser, Rechenzeit höchstens wenig länger |
| 2.14b | Ruhe | Ruhige Aufnahme mit Schalter an | Transkript wie ohne (ruhige Aufnahmen werden nicht verändert) |
| 2.14c | Stimmengewirr | Aufnahme neben laufendem Fernseher oder Gespräch, Schalter an | Ergebnis notieren (das Modell hilft hier laut Research kaum) |
| 2.15 | Neues Parakeet-Modell laden | Falls das Modell noch nicht auf dem Handy ist oder nach „Löschen“: in Spracherkennung laden | Download läuft durch (Prüfsumme passt) |

## 3. Cloud und Claude-Routine (Task_18)

1. Bucket und zwei Tokens anlegen: `docs/cloud-setup.md`, Schritt 1.
2. In der App: Zahnrad → „Cloud-Ablage“ → Werte eintragen → Speichern.
3. Eine Aufnahme machen, syncen, transkribieren lassen → Chip „Hochgeladen“.
4. Am PC (Werte nur in der Shell setzen, siehe `docs/cloud-setup.md`, Schritt 3): `uv run dictula r2 inbox` → zeigt `inbox/…/…_r0000xx.md`.
5. Claude-Routine mit `pipeline/routine.md` einrichten (Geheimnisse `DICTULA_R2_*`), einmal laufen lassen → `results/…md` erscheint, `uv run dictula r2 inbox` ist danach leer.

## 4. Gehäuse V2 (Druck und Passprobe)

Dateien und Montagefolge: `docs/hardware/README.md`, Abschnitt „Gehäuse V2“. Druck mit 0,6-mm-Düse, ohne Stützen.

| # | Prüfung | So geht's | Erwartet |
|---|---|---|---|
| 4.1 | Platine einlegen | Akku und Platine von oben ins Unterteil legen | liegt plan auf Leiste und Eckpfeiler, USB-Buchse im Ausschnitt, kaum seitliches Spiel, Kabel nicht gequetscht |
| 4.2 | Deckel | Deckel lose aufsetzen und andrücken | schließt bündig ohne Spalt; Platine klappert nicht (sonst Maß notieren: Spalt oder Spiel) |
| 4.3 | Taster | Kappe und Taster einsetzen, Deckel auf, 20× drücken | klarer Klick, Kappe kommt jedes Mal zurück, klemmt nicht; Gerät startet normal (Taster nicht dauerhaft gedrückt) |
| 4.4 | USB | USB-C-Kabel einstecken | rastet vollständig ein, Laden und `uv run dictula status --port COM5` funktionieren |
| 4.5 | Mikrofone | Hörprobe wie 1.4 und Links/Rechts wie 1.5 im geschlossenen Gehäuse | Sprache verständlich, beide Kanäle ähnlich laut, kein Dröhnen |
| 4.6 | LEDs | kurz drücken | Statusmuster durch den Deckel erkennbar (sonst helleres Filament oder Fenster nachrüsten) |

Erst nach 4.1–4.4 den Deckel verkleben.

## 6. Gehäuse V3 für Hardware V2 (Druck und Passprobe, Task_34)

Erst wenn die V2-Platinen da sind (Task_37). Dateien und Montage: `docs/hardware/v2/README.md`, Abschnitt „Gehäuse V3“. Druck mit 0,6-mm-Düse, ohne Stützen: `Gehaeuse_V3_Druck.3mf` (beide Teile liegen schon auf ihrer Druckfläche).

| # | Prüfung | So geht's | Erwartet |
|---|---|---|---|
| 6.1 | Platine einlegen | Platine mit der Front (LED-Seite) nach unten in die Schale legen, USB-Buchse zuerst | liegt plan auf Antennenleiste, Dichtringen und Stützen; USB-Buchse mittig in der Öffnung; kaum seitliches Spiel |
| 6.2 | Taster | auf den Punkt an der Seite drücken (Platine eingelegt, Deckel lose auf) | klarer Klick bei leichtem Druck, Zunge federt zurück; ohne Druck kein Dauerdruck (Firmware: Taster nicht gedrückt). Klickt es gar nicht oder ist der Taster dauernd gedrückt: Maß notieren, Parameter `taster_luft` anpassen |
| 6.3 | USB | USB-C-Kabel einstecken | rastet vollständig ein, Laden funktioniert |
| 6.4 | Akku und Deckel | Akku mit Schaumpolster (0,3 mm) auf die Bauteile legen, Deckel aufsetzen | Deckel schließt bündig; nichts klappert; Akku drückt die Platine nicht krumm |
| 6.5 | Mikrofone | Hörprobe wie 1.4 und Links/Rechts wie 1.5 im geschlossenen Gehäuse | beide Kanäle gleich laut, kein Dröhnen oder Pfeifen (Dichtringe dicht) |
| 6.6 | LED | Gerät einschalten | Farbe durch das Fenster gut zu sehen |

Erst nach 6.1–6.4 den Deckel verkleben (zwei Tropfen Sekundenkleber oder dünnes doppelseitiges Klebeband auf dem Steg).

## 7. Firmware auf Hardware V2 (Task_35)

Erst wenn die V2-Platinen da sind (Task_37). Bauen und flashen aus `firmware/`: `..\tools\scripts\idf.ps1 -B build_v2 -D SDKCONFIG=sdkconfig.v2 -p COMx flash`. Speicher: SD-NAND mit Flash-Format 3 (Task_36). Mikrofon-Mitschnitt wie 1.4 mit `uv run dictula dump-pcm`.

| # | Prüfung | So geht's | Erwartet |
|---|---|---|---|
| 7.1 | Start | flashen, Log mitschneiden | Log meldet Hardware V2 und Akkuspannung; `uv run dictula status --port COMx` zeigt „Hardware V2“ |
| 7.2 | PDM-Kanäle | `dump-pcm` 10 s, abwechselnd links und rechts ans Mikrofon klopfen | Klopfen links nur im linken Kanal, rechts nur im rechten. Vertauscht: Kanalzuordnung in `hal_mic.c` tauschen |
| 7.3 | PDM-Bitreihenfolge | Sprache aufnehmen, anhören | klar und laut. Nur Rauschen oder sehr leise: `CONFIG_DICTULA_PDM_LSB_FIRST` umschalten (menuconfig, Dictula) und neu prüfen |
| 7.4 | Pegel und Rauschen | 10 s Stille, dann normale Sprache in 30 cm | Stille ohne Brummen oder Pfeifen, Sprache ähnlich laut wie V1. Bei Klirren oder Rauschen 1,536 MHz Takt testen (`CONFIG_DICTULA_PDM_CLK_1536K`) |
| 7.5 | Akku-Anzeige | `status` am Akku, Spannung am Akku mit Multimeter messen | Prozent passt zur Spannung (Kurve in `batt_meter.c`); weicht die gemessene Spannung > 50 mV ab, Faktor/Kalibrierung notieren |
| 7.6 | Laden | USB einstecken | `status` zeigt „lädt“, nach Ladeende 100 %; ohne Akku flackert die Anzeige nicht |
| 7.7 | Deep Sleep | Gerät abstecken, liegen lassen, Strom in der Akkuleitung messen (µA-Meter) | ~17 µA (gerechnet); ein Tastendruck weckt, das Handy sieht das Gerät danach |
| 7.8 | Motor | einmal halten und loslassen | Doppelpuls (gespeichert) erst nach dem Loslassen, nicht während der Taster gehalten ist; kein hörbares Pfeifen |
| 7.9 | Motor in der Aufnahme | aufnehmen, dabei nichts vibriert; danach anhören | kein Brummen in der Aufnahme; Doppelpuls nach dem Speichern |
| 7.10 | RGB-LED | kurz drücken, laden, Fehler | Farben wie V1 (grün, rot, gelb), keine Fehlfarbe |
| 7.11 | SD-NAND erkannt | flashen, Log mitschneiden | `hal_sd: SD-NAND an: … Blöcke` (~7,5 Mio. bei 4 GB), `MOUNT ok`; `status` zeigt ~61 400 Segmente |
| 7.12 | Aufnahme und Sync | 3 Aufnahmen (eine > 30 s), dann `uv run dictula pull --port COMx --out v2test` | alle drei als Ogg vollständig, Wiedergabe ohne Lücken; danach `status` 0 Aufnahmen |
| 7.13 | Aufnahmebeginn nach Leerlauf | 20 s nichts tun (SD-NAND schaltet ab), dann sofort aufnehmen | Anfang der Aufnahme vollständig (kein abgeschnittenes erstes Wort); sonst Ausschaltzeit `SD_IDLE_OFF_US` oder Recorder-Queue anpassen |
| 7.14 | Stromausfall (Risiko K2, MLC) | 20× während einer Aufnahme den Akku abziehen (Testpad), wieder anschließen, `uv run dictula console --port COMx DLOGSTAT --until DLOGSTAT` | jedes Mal `DLOGSTAT … OK`; ältere Aufnahmen intakt, die abgerissene endet höchstens ~1,3 s vor dem Abriss. Schlägt es fehl: Ergebnis notieren, SLC-Teil (512 MB) erwägen |
| 7.15 | Ruhestrom mit SD-NAND | nach 7.12 abstecken, 30 s warten, Strom messen | wie 7.7 (~17 µA im Deep Sleep): SD-NAND ist stromlos |

## 5. Platine nachmessen (Elektronik-Review, Task_25)

Hintergrund: `docs/hardware/kicad/REVIEW.md`. Die Ergebnisse fließen in das KiCad-Projekt (`tools/scripts/kicad_build.py`) und in die Kennzahlen (`docs/architecture.md`) ein. Mit 5.1 anfangen, das ist sicherheitsrelevant.

| # | Prüfung | So geht's | Erwartet |
|---|---|---|---|
| 5.1 | Ladestrom-Widerstand R9 | Aufdruck des 0603-Widerstands neben dem Lader (SOT-23-5 an der USB-Seite) ablesen oder stromlos zwischen Lader-Pin 5 und GND messen | Wert notieren; 10 k ergibt 100 mA. Unter 5 k (über 200 mA, also mehr als 1 C) bitte melden |
| 5.2 | Akku-Schutzplatine | Kapton am Zellenkopf ansehen | kleine Platine (PCM) vorhanden ja/nein; ohne PCM das Gerät nicht wochenlang leer liegen lassen |
| 5.3 | LDO-Typ | Aufdruck des zweiten SOT-23-5 ablesen | AP2112K-3.3 oder ME6211C33 |
| 5.4 | Ruhestrom | µA-Meter in die Akku-Plus-Litze, je 5 min LIGHT_BUTTON und DEEP_IMU | Werte notieren; gerechnet ~215–248 bzw. ~96–129 µA |
| 5.5 | Taster beim Einschalten | Akku ab- und wieder anlöten oder Labornetzteil an BAT, dabei den Taster halten | startet das Gerät normal? Wenn nicht: Download-Modus, Ausweg EN kurz gegen GND (C11) |
| 5.6 | Ladeende | > 3 h an USB, danach Akkuspannung messen | 4,20 V ± 1 % |
| 5.7 | BLE-Reichweite | RSSI in der App oder mit nRF Connect bei 1, 3 und 5 m | Werte notieren (Antenne liegt dicht an der USB-Buchse) |
| 5.8 | ~~Firmware Task_27 flashen~~ (erledigt 2026-12-05) | `cd firmware; ..\tools\scripts\idf.ps1 -p COM5 flash`, danach `uv run dictula console --port COM5 "WAKEINFO" --until WAKEINFO` | Boot ohne Fehler, `SELFTEST imu … OK` und `SELFTEST nor … OK` (IMU-Init schreibt jetzt `MASTER_CONFIG`) |
| 5.9 | ~~Pins nach Deep Sleep~~ (erledigt 2026-12-05, Aufnahme nach Wake ohne Drops) | `uv run dictula console --port COM5 "DEEPTEST 5" --until "DEEP SLEEP"`, ~15 s warten, dann `REC 3` und `dictula pull` | Wake ok, Aufnahme hörbar, Flash liest/schreibt (Holds an CS/CLK/MOSI/SCK/WS werden gelöst) |
| 5.10 | Ruhestrom mit neuen Pinpegeln | wie 5.4, mit dieser Firmware | Werte notieren; mit 5.4 vergleichen (SCK/WS LOW, CLK/MOSI definiert, IMU-Pullups) |
| 5.11 | Brownout-Schwelle | Labornetzteil an BAT statt Akku, von 3,7 V langsam absenken | Reset bei ~2,9 V (Stufe 4), vorher Aufnahme möglich; Wert notieren |
| 5.12 | Brownout-Wächter ohne USB | nach 5.11 die Spannung wieder auf 3,7 V, USB ab | keine BLE-Sichtbarkeit in der App, Gerät reagiert nicht auf den Taster; Strom im Deep Sleep (wie 5.4), alle 5 min kurz ~1,5 s wach |
| 5.13 | Brownout-Wächter mit USB | im Zustand von 5.12 USB an den PC | spätestens nach 5 min normaler Start (Log `BROWNOUT-Wächter: USB erkannt`), danach BLE und Aufnahme normal |
| 5.14 | Straps nach Brownout | wie 5.11, dabei den Taster halten | Software-Reset liest die Straps nicht neu ein: kein Download-Modus (REVIEW.md C8) |

---
Pflege: Erledigte Prüfungen in den Task-Notizen festhalten und hier abhaken oder entfernen; neue Hardware-Prüfungen hier ergänzen.
