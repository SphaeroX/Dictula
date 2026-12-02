"""WAV-Ausgabe (16-Bit-PCM, Little Endian)."""

import wave
from pathlib import Path


def write_wav(path: str | Path, pcm: bytes, rate: int, channels: int) -> None:
    with wave.open(str(path), "wb") as w:
        w.setnchannels(channels)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm)
