import importlib.util
from pathlib import Path
import struct
import unittest
import zlib

spec = importlib.util.spec_from_file_location(
    "pack_king_art", Path(__file__).resolve().parents[2] / "firmware/cyd/pack_king_art.py"
)
pack = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pack)


class KingArtPackTest(unittest.TestCase):
    def test_format(self):
        header = ("petArtWidth = 28, petArtHeight = 24\n"
                  "petIdleHeight = 23, petIdleFeet = 24\n"
                  "petIdleCenterX = 14\nconst uint16_t petArt[6] = {")
        data = pack.pack_art(header + "0x1234," * (28 * 24 * 6) + "}")
        fields = struct.unpack("<4s6HII", data[:24])
        self.assertEqual(fields[:-1], (b"GKA1", 28, 24, 6, 23, 24, 14, 180))
        self.assertEqual(data[24:], b"\x12\x34" * (28 * 24 * 6))
        self.assertEqual(fields[-1], zlib.crc32(data[24:]))
        with self.assertRaises(ValueError):
            pack.pack_art(header + "0x1234}")
        with self.assertRaises(ValueError):
            pack.pack_art("invalid")
