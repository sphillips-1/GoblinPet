"""Pack the existing private Elite Orc header for the King SD card."""

import argparse
from pathlib import Path
import re
import struct
import zlib


def pack_art(text):
    required = (
        "petArtWidth = 28, petArtHeight = 24",
        "petIdleHeight = 23, petIdleFeet = 24",
        "petIdleCenterX = 14",
        "petArt[6]",
    )
    if not all(item in text for item in required):
        raise ValueError("Unexpected Elite Orc geometry")
    body = text.split("const uint16_t petArt[", 1)[1].split("= {", 1)[1]
    pixels = re.findall(r"0x[0-9a-fA-F]{4}", body)
    if len(pixels) != 28 * 24 * 6:
        raise ValueError("Unexpected Elite Orc pixel count")
    payload = b"".join(struct.pack(">H", int(pixel, 16)) for pixel in pixels)
    return struct.pack("<4s6HII", b"GKA1", 28, 24, 6, 23, 24, 14, 180,
                       zlib.crc32(payload)) + payload


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = pack_art(args.source.read_text(encoding="ascii"))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(data)


if __name__ == "__main__":
    main()
