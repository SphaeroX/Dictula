"""Kommandozeile: uv run python -m dictula_cli <befehl> ..."""

import argparse
import sys
import time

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


def cmd_status(args: argparse.Namespace) -> int:
    from dictula_cli.client import UsbDevice

    with UsbDevice(args.port) as dev:
        h = dev.hello()
        s = dev.status()
        print(
            f"Firmware-Build {h.fw}, Protokoll {h.proto}, boot_id {h.boot_id}, "
            f"Uhr {['unbekannt', 'geschätzt', 'synchronisiert'][h.time_state]}"
        )
        print(
            f"Aufnahmen: {s.recs}, Sektoren belegt {s.sectors_used}/{s.sectors_total}, "
            f"frei {s.sectors_free}, nimmt auf: {'ja' if s.recording else 'nein'}, "
            f"Laufzeit {s.uptime_s} s, Schlafmodus {['LIGHT_BUTTON', 'DEEP_IMU'][s.sleep_mode]}"
            f"{' (IMU-Fallback aktiv)' if s.flags & 1 else ''}, Akku "
            f"{'unbekannt' if s.battery_pct == 255 else str(s.battery_pct) + ' % (geschätzt)'}"
        )
        for e in dev.list_all() if args.list else []:
            print(
                f"  rec {e.rec_id}: {e.frames * 0.02:.1f} s, {e.bytes} B, boot {e.boot_id}, "
                f"unix {e.unix_s} (flags {e.time_flags})"
            )
    return 0


def cmd_set_time(args: argparse.Namespace) -> int:
    from dictula_cli.client import UsbDevice

    with UsbDevice(args.port) as dev:
        ts = dev.set_time(int(time.time() * 1000))
    print(f"Uhrzeit gesetzt, Zustand {ts}")
    return 0


def cmd_pull(args: argparse.Namespace) -> int:
    from dictula_cli.client import UsbDevice
    from dictula_cli.pull import pull

    with UsbDevice(args.port) as dev:
        res = pull(
            dev, args.out, now_ms=int(time.time() * 1000), commit=not args.no_commit, log=print
        )
    print(
        f"geholt {res.pulled}, schon vorhanden {res.skipped}, als synchronisiert markiert "
        f"{res.committed}"
    )
    return 0


def cmd_config(args: argparse.Namespace) -> int:
    from dictula_cli.client import UsbDevice
    from dictula_cli.proto import CONFIG_KEYS, SLEEP_MODES

    with UsbDevice(args.port) as dev:
        if args.action == "get":
            for name, key in CONFIG_KEYS.items():
                print(f"{name}={dev.config(key)}")
            return 0
        for item in args.items:
            name, _, raw = item.partition("=")
            if name not in CONFIG_KEYS or not raw:
                print(f"Unbekannt: {item} (Schlüssel: {', '.join(CONFIG_KEYS)})", file=sys.stderr)
                return 2
            value = SLEEP_MODES[raw] if name == "sleep_mode" and raw in SLEEP_MODES else int(raw)
            print(f"{name}={dev.config(CONFIG_KEYS[name], value)}")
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
    st.add_argument("--port", required=True)
    st.add_argument("--list", action="store_true", help="Aufnahmen auflisten")
    st.set_defaults(func=cmd_status)
    t = sub.add_parser("set-time", help="Uhrzeit des PCs ans Gerät senden")
    t.add_argument("--port", required=True)
    t.set_defaults(func=cmd_set_time)
    pl = sub.add_parser(
        "pull", help="Aufnahmen holen (Ogg Opus/WAV + JSON) und als synchronisiert markieren"
    )
    pl.add_argument("--port", required=True)
    pl.add_argument("--out", default="recordings")
    pl.add_argument(
        "--no-commit", action="store_true", help="auf dem Gerät nicht als synchronisiert markieren"
    )
    pl.set_defaults(func=cmd_pull)
    cf = sub.add_parser("config", help="Einstellungen lesen/setzen, z. B. set sleep_mode=DEEP_IMU")
    cf.add_argument("--port", required=True)
    cf.add_argument("action", choices=["get", "set"])
    cf.add_argument("items", nargs="*", help="name=wert")
    cf.set_defaults(func=cmd_config)
    return p


def main(argv: list[str] | None = None) -> int:
    from dictula_cli.client import ProtocolError

    args = build_parser().parse_args(argv)
    try:
        return args.func(args)
    except ProtocolError as e:
        print(f"Fehler: {e}", file=sys.stderr)
        return 3
