"""Generate the bundled default hotkey cue (data/beep.wav).

Pure standard library; run from the repository root:
    python tools/make_beep.py
"""

from __future__ import annotations

import math
import struct
import wave
from pathlib import Path

SAMPLE_RATE = 44100
OUTPUT = Path(__file__).resolve().parent.parent / "data" / "beep.wav"


def tone(freq: float, duration: float, amplitude: float = 0.5, decay: float = 26.0):
    frames = int(SAMPLE_RATE * duration)
    for i in range(frames):
        t = i / SAMPLE_RATE
        attack = min(1.0, t / 0.004)
        envelope = attack * math.exp(-decay * t)
        yield amplitude * envelope * math.sin(2.0 * math.pi * freq * t)


def main() -> None:
    samples = list(tone(1250.0, 0.055)) + list(tone(1750.0, 0.095))
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(OUTPUT), "wb") as wav:
        wav.setnchannels(1)
        wav.setsampwidth(2)
        wav.setframerate(SAMPLE_RATE)
        wav.writeframes(
            b"".join(
                struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32767))
                for s in samples
            )
        )
    print(f"wrote {OUTPUT} ({OUTPUT.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
