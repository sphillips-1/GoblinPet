"""Host checks for the non-release fixture generator."""
import importlib.util
from pathlib import Path
import runpy
import shutil
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("synthetic", ROOT / "scripts/validate-synthetic-firmware.py")
synthetic = importlib.util.module_from_spec(spec)
spec.loader.exec_module(synthetic)


class FixtureTests(unittest.TestCase):
    def test_generated_stills_and_guard(self):
        with tempfile.TemporaryDirectory() as temp:
            project = Path(temp)
            include = project / "include"
            include.mkdir()
            for name in ("goblin_tiles.h",):
                shutil.copyfile(ROOT / "firmware/cyd/include" / name, include / name)
            for name in ("platformio.ini", "animation_pack.py"):
                shutil.copyfile(ROOT / "firmware/cyd" / name, project / name)
            synthetic.write_fixtures(project)
            self.assertIn("#error Synthetic fixtures are forbidden in production",
                          (include / "camp_tiny_rpg_art.h").read_text())
            self.assertIn("-D GOBLIN_SYNTHETIC_BUILD", (project / "platformio.ini").read_text())
            king = (project / "platformio.ini").read_text().split("[env:camp-king-game-146]")[1]
            self.assertIn("-D GOBLIN_SYNTHETIC_BUILD", king)
            self.assertIn("-D KING_GAME_146", king)
            self.assertEqual((project / "camp_backdrop.rgb565").stat().st_size, 57600)
            leaders, walks = runpy.run_path(str(project / "animation_pack.py"))["stills"]()
            self.assertEqual(len(leaders), 30 * (37 * 29 + 62 * 48))
            self.assertEqual(len(walks["walk0"]), 1368)
            self.assertTrue((project / ".pio/animation_stills.h").is_file())


if __name__ == "__main__":
    unittest.main()
