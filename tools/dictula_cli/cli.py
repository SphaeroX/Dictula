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
    while time.time() < deadline and not watcher.matched:
        for line in watcher.feed(s.read(4096)):
            if not args.filter or args.filter in line:
                print(line, flush=True)
    s.close()
    if not watcher.matched:
        print(f"Zeitlimit: '{args.until}' nicht gesehen", file=sys.stderr)
        return 1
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
    return p


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    return args.func(args)
