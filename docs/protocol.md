# Dictula-Sync-Protokoll

> Wann lesen: bevor du `dictula_core/proto`, `timebase`, einen Transport (USB, BLE), das CLI (`tools/dictula_cli/proto.py`) oder die App-Gegenseite anfasst. Testvektoren: `tests/vectors/protocol/` (erzeugt von `tools/scripts/gen_proto_vectors.py`, unabhängig vom CLI-Code).

Version 1. Transportunabhängig: dieselben Rahmen laufen über USB-Serial-JTAG (Task_08) und BLE (Task_11). Alle Zahlen Little Endian. CRC = CRC-32/ISO-HDLC (wie `crc32_compute`, zlib).

## Rahmen

| Offset | Größe | Feld |
|---|---|---|
| 0 | 2 | Magic `0xD1 0xC7` (keine ASCII-Bytes, damit Rahmen nie mit Text-Entwicklungsbefehlen auf derselben Leitung kollidieren) |
| 2 | 1 | `version` = 1 |
| 3 | 1 | `type`: Befehl (Host → Gerät) bzw. `type \| 0x80` als Antwort |
| 4 | 2 | `seq`: vom Host gewählt, in der Antwort zurückgegeben |
| 6 | 2 | `len`: Länge der Nutzdaten, max. 4096 |
| 8 | len | Nutzdaten |
| 8+len | 4 | CRC über Bytes 2 … 8+len−1 (ohne Magic) |

- Auf USB teilen sich Rahmen und Logtext denselben Strom; Empfänger suchen das Magic, prüfen Version, Länge und CRC und überspringen sonst ein Byte.
- Rahmen mit falscher CRC werden verworfen, ohne Antwort. Der Host wiederholt nach Timeout (gleiche `seq`; alle Befehle sind wiederholbar).
- Jede Antwort beginnt mit `status` (u8).

## Status

| Wert | Name | Bedeutung |
|---|---|---|
| 0 | OK | |
| 1 | UNKNOWN_CMD | `type` unbekannt |
| 2 | BAD_ARG | Nutzdaten zu kurz oder Wert außerhalb |
| 3 | NOT_FOUND | Aufnahme existiert nicht (mehr) |
| 4 | CRC_MISMATCH | COMMIT: CRC passt nicht zum Inhalt |
| 5 | BUSY | Aufnahme läuft, Befehl jetzt nicht möglich |
| 6 | IO_ERROR | Flash-Fehler; `READ` zusätzlich bei Page-CRC-Fehler |
| 7 | UNSUPPORTED | Version oder Befehl (z. B. OTA) nicht implementiert |

## Befehle

| type | Name | Anfrage | Antwort (nach `status`) |
|---|---|---|---|
| 0x01 | HELLO | – | `proto` u8, `fw` u32 (Build-Nummer), `boot_id` u32, `rtc_ms` u32, `time_state` u8, `codec` u8, `max_payload` u16, `hw` u8 (Task_35: 0 = Hardware V1, 1 = V2; fehlt bei älterer Firmware → 0) |
| 0x02 | SET_TIME | `unix_ms` u64 | `time_state` u8 |
| 0x03 | STATUS | – | `sectors_total` u16, `sectors_used` u16, `sectors_free` u16, `recs` u16, `recording` u8, `battery_pct` u8 (255 = unbekannt), `uptime_s` u32, `flags` u8, `sleep_mode` u8 |
| 0x04 | LIST | `after_id` u32, `max` u8 | `count` u8, dann `count` × Eintrag (32 B) |
| 0x05 | READ | `rec_id` u32, `offset` u32, `len` u16 | `rec_id` u32, `offset` u32, Daten (0 … len B) |
| 0x06 | COMMIT | `rec_id` u32, `crc` u32 | – |
| 0x07 | DISCARD | `rec_id` u32 | – |
| 0x08 | CONFIG_GET | `key` u16 | `key` u16, `value` i32 |
| 0x09 | CONFIG_SET | `key` u16, `value` i32 | `key` u16, `value` i32 (gespeicherter Wert) |
| 0x0A | BATTERY_FULL | – | `battery_pct` u8 (Akkuschätzung auf 100 %, in NVS) |
| 0x0B | UNPAIR | – | – (Gerät löscht nach ~0,3 s alle Bonds und nimmt auf dieser Verbindung keine Befehle mehr an; die Gegenseite trennt) |
| 0x0C | NOTE_CLOSE | – | – (Task_26: offene Notiz abschließen; `BUSY`, solange ein Segment aufgenommen oder geschrieben wird, die Notiz bleibt dann offen. Ältere Firmware: `UNKNOWN_CMD`) |
| 0x10 | OTA_BEGIN | `size` u32, `sha256` 32 B | `offset` u32 (ab hier senden; > 0 = Fortsetzen) |
| 0x11 | OTA_DATA | `offset` u32, Daten (1 … 4092 B) | `next` u32 (nächster erwarteter Offset, **auch bei BAD_ARG**) |
| 0x12 | OTA_END | – | – (OK: Gerät startet nach ~0,5 s ins neue Image) |
| 0x13 | OTA_ABORT | – | – |
| 0x14–0x1F | reserviert | – | UNSUPPORTED |

### LIST-Eintrag (32 B)

`rec_id` u32, `bytes` u32 (Länge Frame-Strom), `frames` u32, `boot_id` u32, `rtc_ms` u32, `unix_s` u32 (0 = unbekannt), `codec` u8, `time_flags` u8 (0 = unbekannt, 1 = geschätzt, 2 = synchronisiert), `preskip` u16 (48-kHz-Samples), `chunks` u16, `note_off` u16 (Task_26; bis Firmware-Build 12 immer 0).

**Notizen (Task_26):** Segmente mit gleicher `note_id` = `rec_id` − `note_off` gehören zu einer Notiz und werden vom Host in `rec_id`-Reihenfolge zu einer Datei verkettet (Zeit, Codec und `preskip` vom ersten gelisteten Segment). Segmente der **offenen** Notiz meldet LIST erst nach ihrem Abschluss (STATUS-Bit 3). `READ` und `COMMIT` bleiben je Segment; der Host bestätigt jedes Segment mit dessen eigener CRC. Ein Folgesegment beginnt mit einem 150-ms-Piepton (880 Hz), den die Firmware vor das Audio legt, damit die Grenze in der Datei hörbar ist. Ein Host, der `note_off` ignoriert, sieht jedes Segment als eigene Aufnahme. Ein **manueller** Sync (`dictula pull`, „Synchronisieren“ in der App) sendet vorher `NOTE_CLOSE` und holt so auch die gerade offene Notiz; der automatische Sync der App beim Verbinden lässt sie offen (`dictula pull --keep-note-open` ebenso).

Aufsteigend nach `rec_id`; der Host blättert mit `after_id` = letzte erhaltene ID, bis `count` = 0.

### READ / Fortsetzen

`READ` liefert den Frame-Strom (`[len u16][Paket]`…, siehe `docs/flash-format.md`) ab `offset`. Am Ende kommen weniger Bytes als angefragt (0 = Ende). Ein abgebrochener Transfer wird mit dem nächsten `offset` fortgesetzt.

### COMMIT

Das Gerät berechnet die CRC über den gesamten Frame-Strom der Aufnahme und markiert sie nur bei Übereinstimmung als `synced`. Eine bereits synchronisierte Aufnahme liefert NOT_FOUND – der Host wertet das bei einer Wiederholung als Erfolg, wenn er die Datei schon hat.

## Firmware-Update (OTA, Task_19)

- Ziel ist der jeweils andere App-Slot (`ota_0`/`ota_1`, je 1,875 MB). `OTA_BEGIN` prüft die Größe (1 … Slotgröße, sonst BAD_ARG), löscht den Slot (bis ~10 s, Host-Timeout ≥ 30 s) und antwortet mit `offset` 0. Während einer Aufnahme: BUSY.
- **Fortsetzen:** Ein erneutes `OTA_BEGIN` mit gleicher Größe und gleichem SHA-256 in derselben Boot-Sitzung antwortet mit dem bisher geschriebenen `offset`; der Host sendet ab dort weiter. Ein anderes Image beginnt von vorn.
- `OTA_DATA` muss lückenlos und in Reihenfolge kommen (`offset` = bisher geschrieben). Abweichung oder Überlänge → BAD_ARG mit dem erwarteten `next`; der Host setzt dort fort.
- `OTA_END`: SHA-256 über alle Bytes stimmt nicht → CRC_MISMATCH (Image verworfen, neues BEGIN nötig); Image ungültig (ESP-Format) → IO_ERROR; sonst Boot-Partition umschalten, OK senden, Neustart.
- **Rollback:** Das neue Image läuft zuerst auf Probe (`CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE`). Nach dem Start prüft es den Aufnahmespeicher (Mount mit Ring-Recovery); erst dann gilt es als gültig. Schlägt der Selbsttest fehl oder startet es nicht bis dahin, kehrt der Bootloader beim nächsten Start zur alten Firmware zurück.
- Nach einem bestätigten Update öffnet das Gerät ein 60-s-Advertising-Fenster (wie ein Kurzklick), damit die App wieder verbindet und die Build-Nummer prüft.
- USB: höchstens ein OTA-Rahmen gleichzeitig unterwegs (Empfangspuffer des Geräts 4,5 KB).

## Konfiguration (CONFIG_GET/SET)

| key | Name | Bereich | Default | Wirkung |
|---|---|---|---|---|
| 1 | hold_ms | 500 … 2000 (begrenzt) | 1000 | Haltezeit bis Aufnahmestart |
| 2 | sleep_mode | 0 = LIGHT_BUTTON, 1 = DEEP_IMU (V2: Deep Sleep mit Taster-Wake) | V1: 0, V2: 1 | beim nächsten Einschlafen |
| 3 | imu_wake_threshold | 0 = empfindlich (62,5 mg), 1 = mittel (156 mg), 2 = unempfindlich (312 mg) | 1 | beim nächsten Deep Sleep |
| 4 | imu_wake_source | 0 = Bewegung (Tap reserviert, siehe `docs/research/Task_10-deep-sleep-imu.md`) | 0 | – |
| 5 | awake_window_s | 15 … 600 (begrenzt) | 60 | Wachfenster nach Wake im DEEP_IMU-Modus |
| 6 | note_timeout_min | 0 = aus, 1 … 60 (begrenzt, negativ → 0) | 10 | offene Notiz nach so vielen Minuten ohne Aktivität abschließen (Task_26); 0 = nie automatisch, nur Tipp, `NOTE_CLOSE`, USB, Speicher voll oder Neustart |
| 7 | opus_kbps | 16, 24, 32 (andere → BAD_ARG) | V1: 16, V2: 24 | Opus-Bitrate ab der nächsten Aufnahme (Task_35, Entscheidung E7) |

Werte außerhalb einer Aufzählung (sleep_mode, imu_wake_threshold, imu_wake_source, opus_kbps) → BAD_ARG; Bereichswerte werden begrenzt und der gespeicherte Wert zurückgegeben. Alle Werte liegen in NVS und überleben Resets.

**Hardware V2 (Task_35):** `hw` steht am Ende von HELLO, damit ältere Hosts (feste Länge) es überlesen. Auf V2 ist `battery_pct` gemessen (Spannung an SYS, `dictula_core/batt_meter`), mit USB der letzte Wert vor dem Einstecken bzw. 100 nach Ladeende. `sleep_mode` 1 heißt auf V2 Deep Sleep mit Wecken über den Taster (keine IMU); die Schlüssel 3 und 4 haben dort keine Wirkung, Host-Oberflächen blenden sie aus. **Speicher (Task_36):** `sectors_total`/`sectors_used`/`sectors_free` zählen auf V2 Segmente à 64 KB (Flash-Format 3, `docs/flash-format.md`), auf V1 Sektoren à 4 KB; `sectors_free` sind auf V2 die noch beschreibbaren Segmente des Rings. Hosts rechnen die freie Zeit mit `hw` und der Opus-Bitrate (Bytes/s = kbps × 125 + 100). Frame-Strom, LIST, READ und COMMIT sind auf beiden Boards gleich.

### STATUS-flags

| Bit | Bedeutung |
|---|---|
| 0 | IMU-Fallback aktiv: DEEP_IMU gewählt, aber IMU stumm oder INT1 dauerhaft aktiv → Gerät nutzt LIGHT_BUTTON |
| 1 | Akku niedrig (Schätzung) |
| 2 | Uhr in dieser Boot-Sitzung synchronisiert |
| 3 | Notiz offen: ihre Segmente fehlen in LIST, bis Tipp auf den Taster, `NOTE_CLOSE`, Zeitfenster, USB oder Neustart sie abschließt (Task_26) |
| 4 | Lädt: Hardware V2 am USB, Ladestatus STAT2 stabil LOW (Task_35); V1 immer 0 |

## Zeitbasis

- Das Gerät hat keine Echtzeituhr. Zeitpunkte sind `(boot_id, rtc_ms)`.
- `SET_TIME` legt einen Anker `(boot_id, rtc_ms, unix_ms)` an (bis zu 8 in NVS).
- `unix_s` einer Aufnahme: mit zwei Ankern derselben Boot-Sitzung linear inter-/extrapoliert (Drift-Korrektur, `time_flags` = 2), mit einem Anker per Offset (`time_flags` = 2, wenn der Anker nach der Aufnahme liegt und < 24 h entfernt, sonst 1), ohne Anker 0 (`time_flags` = 0; der Host schätzt dann selbst, z. B. aus der Reihenfolge).

## Transport USB

Rahmen laufen über die USB-Serial-JTAG-Konsole des Geräts, zwischen den Logzeilen. Host öffnet den Port mit DTR = RTS = 0 (kein Reset). Textbefehle (`DLOGSTAT`, `REC 30` …) bleiben für die Entwicklung erhalten; sie bestehen nur aus ASCII und enden mit `
`.

## Transport BLE (Task_11)

| Element | UUID | Eigenschaften |
|---|---|---|
| Service „Dictula Sync“ | `d1c70001-7c3e-4b9a-9a52-6469637461a1` | primär, im Advertising enthalten |
| CMD (Host → Gerät) | `d1c70002-7c3e-4b9a-9a52-6469637461a1` | Write, Write Without Response; **verschlüsselt** |
| RSP (Gerät → Host) | `d1c70003-7c3e-4b9a-9a52-6469637461a1` | Notify; Notifications nur auf verschlüsselten, autorisierten Verbindungen |

- **Bytestrom:** Beide Richtungen sind ein Bytestrom wie auf USB. Der Host zerlegt einen Rahmen in Writes ≤ (ATT-MTU − 3), das Gerät seine Antworten in Notifications ≤ (ATT-MTU − 3). Empfänger setzen mit demselben Rahmen-Parser (Magic, Länge, CRC) zusammen. Eine verlorene Notification (nur bei Verbindungsabbruch möglich) führt zu einem CRC-Fehler bzw. Timeout → der Host wiederholt; `READ` setzt per Offset fort.
- **Verbindung:** ATT-MTU 247 angefragt, Data Length Extension 251 B, 2M-PHY bevorzugt.
- **Sicherheit:** LE Secure Connections, Bonding, „Just Works“ (das Gerät hat keine Anzeige). Ein Gerät, das nicht gebondet ist, darf nur während des **Pairing-Fensters** koppeln; außerhalb trennt das Gerät neue Peers nach der Verschlüsselung. Befehle werden nur von verschlüsselten Verbindungen mit gebondetem Peer angenommen.
- **Pairing-Geste:** **Dreifachklick** (drei Kurzklicks innerhalb von 1,5 s) öffnet das Pairing-Fenster für 120 s (LED „Advertising“). Der Entwicklungsbefehl `BLEPAIR` auf USB tut dasselbe, `BLEUNPAIR` löscht alle Bonds.
- **Advertising nur bei Bedarf:** 60 s nach jedem gespeicherten Segment (damit die App verbunden ist und „Synchronisieren“ die Notiz per `NOTE_CLOSE` abschließen kann) und nach dem automatischen Abschluss einer Notiz (Zeitfenster, USB, Speicher voll; Task_26), 60 s nach einem Kurzklick, 120 s im Pairing-Fenster, dauerhaft solange USB verbunden ist; während einer Verbindung kein Advertising. Außerhalb dieser Fenster ist der Bluetooth-Controller ausgeschaltet (Light Sleep möglich). Gerätename `Dictula-XXXX` (letzte zwei Bytes der BLE-Adresse).

## Ablauf `dictula pull` (App: gleicher Ablauf, `app/lib/sync/sync_engine.dart`)

1. `HELLO`, `SET_TIME` (Uhr des PCs).
2. `LIST` blättern, Einträge nach `note_id` gruppieren (Task_26).
3. Pro Notiz (alle Segmente verkettet in eine `.part`, fortsetzbar über die Segmente hinweg): `READ` in Blöcken (2048 B) in `<ziel>/<name>.part` (Fortsetzen ab Dateigröße), CRC lokal berechnen, als Ogg-Opus (`.opus`) bzw. WAV (ADPCM) plus JSON-Metadaten schreiben, dann `COMMIT(rec_id, crc)` **je Segment** und `.part` löschen. Das JSON enthält `segments` (`rec_id`, `bytes`, `frames`, `crc32` je Segment); `rec_id` der Datei ist die `note_id`.
4. Existiert die fertige Datei schon (Abbruch nach dem Schreiben, vor dem COMMIT), wird nur noch der COMMIT geschickt – auch wenn nur noch ein Teil der Segmente gelistet ist (die übrigen waren schon bestätigt).

---
Pflege: Jede Protokolländerung erhöht `version`, wird hier zuerst beschrieben und mit Testvektoren in C, Python und Dart abgesichert.
