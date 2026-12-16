"""Kommandozeile: uv run python -m dictula_cli <befehl> ..."""

import argparse
import sys
import time
from pathlib import Path

from dictula_cli.pcm_stream import PcmStreamParser, collect_pcm
from dictula_cli.wav import write_wav

SAMPLE_RATE = 16000


def open_port(port: str):
    import serial

    s = serial.Serial()
    s.port = port
    s.baudrate = 115200
    s.timeout = 0.05
    # DTR/RTS vor dem Öffnen auf inaktiv: verhindert einen Reset über USB-Serial-JTAG.
    s.dtr = False
    s.rts = False
    s.open()
    return s


def cmd_dump_pcm(args: argparse.Namespace) -> int:
    ms = 0 if args.button else int(args.seconds * 1000)
    mode = "s" if args.stereo else "m"
    s = open_port(args.port)
    s.reset_input_buffer()
    s.write(f"DUMP {ms} {mode}\n".encode())
    if args.button:
        print("Button am Gerät halten (Mitschnitt läuft ab Druck bis zum Loslassen) ...")
    parser = PcmStreamParser()
    frames = []
    deadline = time.time() + (args.seconds + 5 if not args.button else 600)
    done = False
    while time.time() < deadline and not done:
        for f in parser.feed(s.read(8192)):
            frames.append(f)
            if f.ftype == 2:
                done = True
                break
    s.close()
    res = collect_pcm(frames)
    if not res.pcm:
        print("Keine PCM-Daten empfangen.", file=sys.stderr)
        return 1
    write_wav(args.out, res.pcm, SAMPLE_RATE, res.channels)
    secs = len(res.pcm) / (2 * res.channels * SAMPLE_RATE)
    print(
        f"{args.out}: {secs:.1f} s, {res.channels} Kanal/Kanäle, "
        f"fehlende Rahmen={res.missing_frames}, Geräte-Drops={res.device_dropped}, "
        f"CRC-Fehler={parser.bad_crc}, vollständig={res.complete}"
    )
    return 0 if res.complete and res.missing_frames == 0 and res.device_dropped == 0 else 2


def cmd_console(args: argparse.Namespace) -> int:
    from dictula_cli.console import LineWatcher

    if args.reset:
        import serial

        # Mit Standard-DTR/RTS öffnen, dann Reset-Puls (RTS bei DTR=0). Wird der Port mit
        # DTR/RTS=0 geöffnet, liefert er nach dem Chip-Reset keine Daten mehr (am Gerät getestet).
        s = serial.Serial(args.port, 115200, timeout=0.05)
        s.dtr = False
        s.rts = True
        time.sleep(0.1)
        s.rts = False
    else:
        s = open_port(args.port)
    watcher = LineWatcher(args.until)
    if args.command:
        time.sleep(args.delay)
        s.write((args.command + "\n").encode())
    deadline = time.time() + args.timeout
    import serial

    try:
        while time.time() < deadline and not watcher.matched:
            for line in watcher.feed(s.read(4096)):
                if not args.filter or args.filter in line:
                    print(line, flush=True)
    except serial.SerialException:
        print("Verbindung getrennt (Gerät schläft oder startet neu)", file=sys.stderr)
        return 0 if watcher.matched else 1
    s.close()
    if not watcher.matched:
        print(f"Zeitlimit: '{args.until}' nicht gesehen", file=sys.stderr)
        return 1
    return 0


def open_device(args: argparse.Namespace):
    """USB (--port) oder BLE (--ble [ADRESSE], optional --pair)."""
    from dictula_cli.client import Device, UsbDevice

    if getattr(args, "ble", None) is not None:
        from dictula_cli.ble import BleTransport

        t = BleTransport(args.ble or None, pair=args.pair)
        print(f"BLE verbunden: {t.device.address}, MTU-Nutzlast {t.max_write} B", file=sys.stderr)
        return Device(t, timeout=5.0)
    if not args.port:
        raise SystemExit("--port oder --ble angeben")
    return UsbDevice(args.port)


def cmd_ble_scan(args: argparse.Namespace) -> int:
    from dictula_cli.ble import scan

    found = scan(args.timeout)
    for addr, name, rssi in found:
        print(f"{addr}  {name}  RSSI {rssi}")
    if not found:
        print("Kein Dictula sichtbar (Kurzklick öffnet 60 s Advertising, USB dauerhaft)")
    return 0 if found else 1


def hardware_name(hw: int) -> str:
    return "V2" if hw == 1 else "V1"


def battery_text(s, hw: int) -> str:
    """Akku aus STATUS: V1 schätzt aus der Nutzungszeit, V2 misst die Spannung (Task_35)."""
    from dictula_cli.proto import Status

    if s.battery_pct == 255:
        return "unbekannt"
    text = f"{s.battery_pct} % ({'gemessen' if hw == 1 else 'geschätzt'})"
    return text + (", lädt" if s.flags & Status.FLAG_CHARGING else "")


def cmd_status(args: argparse.Namespace) -> int:
    from dictula_cli.proto import Status

    with open_device(args) as dev:
        h = dev.hello()
        s = dev.status()
        print(
            f"Hardware {hardware_name(h.hw)}, Firmware-Build {h.fw}, Protokoll {h.proto}, "
            f"boot_id {h.boot_id}, "
            f"Uhr {['unbekannt', 'geschätzt', 'synchronisiert'][h.time_state]}"
        )
        print(
            f"Aufnahmen: {s.recs}, Sektoren belegt {s.sectors_used}/{s.sectors_total}, "
            f"frei {s.sectors_free}, nimmt auf: {'ja' if s.recording else 'nein'}, "
            f"Laufzeit {s.uptime_s} s, Schlafmodus {['LIGHT_BUTTON', 'DEEP_IMU'][s.sleep_mode]}"
            f"{' (IMU-Fallback aktiv)' if s.flags & 1 else ''}, Akku {battery_text(s, h.hw)}"
            f"{', Notiz offen (Kurzklick schließt ab)' if s.flags & Status.FLAG_NOTE_OPEN else ''}"
        )
        for e in dev.list_all() if args.list else []:
            print(
                f"  rec {e.rec_id}: {e.frames * 0.02:.1f} s, {e.bytes} B, boot {e.boot_id}, "
                f"unix {e.unix_s} (flags {e.time_flags})"
                f"{f', Notiz {e.note_id}' if e.note_off else ''}"
            )
    return 0


def cmd_set_time(args: argparse.Namespace) -> int:
    with open_device(args) as dev:
        ts = dev.set_time(int(time.time() * 1000))
    print(f"Uhrzeit gesetzt, Zustand {ts}")
    return 0


def cmd_pull(args: argparse.Namespace) -> int:
    from dictula_cli.pull import pull

    with open_device(args) as dev:
        t0 = time.time()
        res = pull(
            dev,
            args.out,
            now_ms=int(time.time() * 1000),
            commit=not args.no_commit,
            log=print,
            close_note=not args.keep_note_open,
        )
        secs = time.time() - t0
    print(
        f"geholt {res.pulled}, schon vorhanden {res.skipped}, als synchronisiert markiert "
        f"{res.committed}; {res.bytes_read} B in {secs:.1f} s = "
        f"{res.bytes_read / 1024 / max(secs, 1e-3):.1f} KB/s"
    )
    return 0


def cmd_config(args: argparse.Namespace) -> int:
    from dictula_cli.client import ProtocolError
    from dictula_cli.proto import CONFIG_KEYS, SLEEP_MODES

    with open_device(args) as dev:
        if args.action == "get":
            for name, key in CONFIG_KEYS.items():
                try:
                    print(f"{name}={dev.config(key)}")
                except ProtocolError:
                    print(f"{name}=– (ältere Firmware)")
            return 0
        for item in args.items:
            name, _, raw = item.partition("=")
            if name not in CONFIG_KEYS or not raw:
                print(f"Unbekannt: {item} (Schlüssel: {', '.join(CONFIG_KEYS)})", file=sys.stderr)
                return 2
            value = SLEEP_MODES[raw] if name == "sleep_mode" and raw in SLEEP_MODES else int(raw)
            print(f"{name}={dev.config(CONFIG_KEYS[name], value)}")
    return 0


def cmd_battery_full(args: argparse.Namespace) -> int:
    with open_device(args) as dev:
        print(f"Akku geschätzt {dev.battery_full()} %")
    return 0


def cmd_unpair(args: argparse.Namespace) -> int:
    with open_device(args) as dev:
        dev.unpair()
    print("Kopplungen auf dem Gerät gelöscht (neu koppeln: Dreifachklick)")
    return 0


def cmd_ota(args: argparse.Namespace) -> int:
    """Firmware-Update über das Protokoll (USB oder BLE), danach Version prüfen."""
    from dictula_cli.ota import check_image

    image = Path(args.image).read_bytes()
    check_image(image)
    t0 = time.time()
    with open_device(args) as dev:
        before = dev.hello().fw
        print(f"Firmware-Build vorher: {before}, Image {len(image)} B", file=sys.stderr)
        last = [-1]

        def show(done: int) -> None:
            pct = done * 100 // len(image)
            if pct != last[0] and pct % 5 == 0:
                last[0] = pct
                print(f"  {pct:3d} %  {done} B", file=sys.stderr)

        dev.ota(image, chunk=args.chunk, progress=show)
    secs = time.time() - t0
    print(f"übertragen in {secs:.1f} s ({len(image) / secs / 1024:.1f} KB/s), Gerät startet neu …")
    if args.no_verify:
        return 0
    time.sleep(args.wait)
    with open_device(args) as dev:
        after = dev.hello().fw
    print(f"Firmware-Build nachher: {after}")
    return 0 if after != before or args.same_ok else 4


def cmd_r2(args: argparse.Namespace) -> int:
    """Zugriff auf den R2-Bucket für die Claude-Routine (pipeline/routine.md)."""
    from dictula_cli import r2

    b = r2.config_from_env()
    if args.action == "inbox":
        for k in r2.pending(b):
            print(k)
    elif args.action == "get":
        sys.stdout.buffer.write(b.get(args.key))
        sys.stdout.buffer.write(chr(10).encode())
        sys.stdout.flush()
    elif args.action == "put":
        md = args.key.endswith(".md")
        ctype = "text/markdown; charset=utf-8" if md else "application/octet-stream"
        b.put(args.key, Path(args.file).read_bytes(), ctype)
    elif args.action == "mark":
        r2.mark_processed(b, args.key, args.result)
    return 0


def cmd_flash_inspect(args: argparse.Namespace) -> int:
    """Kartenabbild der Hardware V2 (Flash-Format 3) lesen, ohne etwas zu ändern."""
    from dictula_cli import flash3

    img = Path(args.image).read_bytes()
    log = flash3.scan(img)
    print(
        f"Segmente {log.nseg}, next_seq {log.next_seq}, next_rec {log.next_rec}, "
        f"{'Checkpoint' if log.from_checkpoint else 'ohne Checkpoint (Suche)'}"
    )
    for r in log.recordings:
        state = ("synchronisiert" if r.synced else "verworfen" if r.discarded else "offen") + (
            ", abgerissen" if r.open else ""
        )
        print(
            f"  rec {r.rec_id}: {r.frames} Frames, {r.bytes} B, {r.chunks} Segment(e) ab "
            f"{r.first_seq}, Notiz {r.note_id}{' (Ende)' if r.note_end else ''}, {state}"
        )
    if args.export:
        out = Path(args.export)
        out.mkdir(parents=True, exist_ok=True)
        for r in log.pending():
            (out / f"rec_{r.rec_id}.frames").write_bytes(flash3.read_stream(img, log, r.rec_id))
    return 0


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(prog="dictula", description="Dictula Referenz-Client")
    sub = p.add_subparsers(dest="cmd", required=True)
    d = sub.add_parser("dump-pcm", help="Mikrofon-Mitschnitt über USB als WAV speichern")
    d.add_argument("--port", required=True, help="z. B. COM5")
    d.add_argument("--seconds", type=float, default=10.0)
    d.add_argument("--out", default="dump.wav")
    d.add_argument("--stereo", action="store_true", help="Rohdaten L/R statt DSP-Mono")
    d.add_argument("--button", action="store_true", help="Mitschnitt per Button statt Dauer")
    d.set_defaults(func=cmd_dump_pcm)
    c = sub.add_parser("console", help="Entwicklungsbefehl senden und Log bis zu einer Zeile lesen")
    c.add_argument("--port", required=True)
    c.add_argument("command", nargs="?", default="", help="z. B. NORTEST, DLOGSTAT")
    c.add_argument("--until", default=r"$^", help="Regex, bei dem beendet wird")
    c.add_argument("--timeout", type=float, default=10.0)
    c.add_argument("--reset", action="store_true", help="Gerät vorher zurücksetzen")
    c.add_argument("--delay", type=float, default=0.3, help="Wartezeit vor dem Befehl (s)")
    c.add_argument("--filter", default="", help="nur Zeilen mit diesem Text ausgeben")
    c.set_defaults(func=cmd_console)
    st = sub.add_parser("status", help="Gerätestatus (Protokoll)")
    st.add_argument("--port")
    st.add_argument("--ble", nargs="?", const="", help="über BLE (optional Adresse)")
    st.add_argument("--pair", action="store_true", help="vor dem Zugriff koppeln")
    st.add_argument("--list", action="store_true", help="Aufnahmen auflisten")
    st.set_defaults(func=cmd_status)
    t = sub.add_parser("set-time", help="Uhrzeit des PCs ans Gerät senden")
    t.add_argument("--port")
    t.add_argument("--ble", nargs="?", const="", help="über BLE (optional Adresse)")
    t.add_argument("--pair", action="store_true", help="vor dem Zugriff koppeln")
    t.set_defaults(func=cmd_set_time)
    pl = sub.add_parser(
        "pull", help="Aufnahmen holen (Ogg Opus/WAV + JSON) und als synchronisiert markieren"
    )
    pl.add_argument("--port")
    pl.add_argument("--ble", nargs="?", const="", help="über BLE (optional Adresse)")
    pl.add_argument("--pair", action="store_true", help="vor dem Zugriff koppeln")
    pl.add_argument("--out", default="recordings")
    pl.add_argument(
        "--no-commit", action="store_true", help="auf dem Gerät nicht als synchronisiert markieren"
    )
    pl.add_argument(
        "--keep-note-open",
        action="store_true",
        help="offene Notiz nicht abschließen (sonst schließt pull sie vorher ab)",
    )
    pl.set_defaults(func=cmd_pull)
    cf = sub.add_parser("config", help="Einstellungen lesen/setzen, z. B. set sleep_mode=DEEP_IMU")
    cf.add_argument("--port")
    cf.add_argument("--ble", nargs="?", const="", help="über BLE (optional Adresse)")
    cf.add_argument("--pair", action="store_true", help="vor dem Zugriff koppeln")
    cf.add_argument("action", choices=["get", "set"])
    cf.add_argument("items", nargs="*", help="name=wert")
    cf.set_defaults(func=cmd_config)
    bs = sub.add_parser("ble-scan", help="Dictula-Geräte in Funkreichweite suchen")
    bs.add_argument("--timeout", type=float, default=8.0)
    bs.set_defaults(func=cmd_ble_scan)
    for name, fn, hlp in (
        ("battery-full", cmd_battery_full, "Akkuschätzung auf 100 % setzen (nach vollem Laden)"),
        ("unpair", cmd_unpair, "alle Kopplungen auf dem Gerät löschen"),
    ):
        m = sub.add_parser(name, help=hlp)
        m.add_argument("--port")
        m.add_argument("--ble", nargs="?", const="", help="über BLE (optional Adresse)")
        m.add_argument("--pair", action="store_true", help="vor dem Zugriff koppeln")
        m.set_defaults(func=fn)
    ot = sub.add_parser("ota", help="Firmware-Image (firmware/build/dictula.bin) einspielen")
    ot.add_argument("image")
    ot.add_argument("--port")
    ot.add_argument("--ble", nargs="?", const="", help="über BLE (optional Adresse)")
    ot.add_argument("--pair", action="store_true", help="vor dem Zugriff koppeln")
    ot.add_argument("--chunk", type=int, default=4092, help="Bytes je OTA_DATA (max. 4092)")
    ot.add_argument("--wait", type=float, default=6.0, help="Sekunden bis zur Versionsprüfung")
    ot.add_argument("--no-verify", action="store_true", help="Version danach nicht prüfen")
    ot.add_argument("--same-ok", action="store_true", help="gleiche Build-Nummer gilt als Erfolg")
    ot.set_defaults(func=cmd_ota)
    rr = sub.add_parser("r2", help="R2-Bucket für die Claude-Routine (inbox, get, put, mark)")
    rsub = rr.add_subparsers(dest="action", required=True)
    rsub.add_parser("inbox", help="unverarbeitete Transkripte auflisten")
    g = rsub.add_parser("get", help="Objekt ausgeben")
    g.add_argument("key")
    pu = rsub.add_parser("put", help="Datei hochladen")
    pu.add_argument("key")
    pu.add_argument("file")
    mk = rsub.add_parser("mark", help="Transkript als verarbeitet markieren")
    mk.add_argument("key")
    mk.add_argument("--result", default=None, help="Schlüssel des Ergebnisses")
    rr.set_defaults(func=cmd_r2)
    fi = sub.add_parser("flash-inspect", help="Kartenabbild der Hardware V2 lesen (Format 3)")
    fi.add_argument("image", help="Abbild der SD-NAND-Karte (z. B. mit dd gezogen)")
    fi.add_argument("--export", help="Ordner: Frame-Ströme offener Aufnahmen als .frames")
    fi.set_defaults(func=cmd_flash_inspect)
    return p


def main(argv: list[str] | None = None) -> int:
    from dictula_cli.client import ProtocolError

    args = build_parser().parse_args(argv)
    try:
        return args.func(args)
    except ProtocolError as e:
        print(f"Fehler: {e}", file=sys.stderr)
        return 3
