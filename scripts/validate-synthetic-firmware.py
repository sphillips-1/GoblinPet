"""Compile Ant, Cat and King with generated geometry only. Never produces release images."""
import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
PIO_VERSION = "6.1.19"


def pixels(width, height, frame=0):
    """An original moving diamond on a transparent canvas."""
    return [
        (0x07E0 if (x + frame) % 3 else 0xFFE0)
        if abs(x - width // 2) + abs(y - height // 2) < min(width, height) // 3
        else 0xF81F
        for y in range(height) for x in range(width)
    ]


def write_fixtures(project):
    include = project / "include"
    guard = '#pragma once\n#ifndef GOBLIN_SYNTHETIC_BUILD\n#error Synthetic fixtures are forbidden in production\n#endif\n'
    parts = [guard, "constexpr uint16_t petTransparent=0xf81f;\n#ifndef CYD_PET_CAT\n"]
    for index, (width, height) in enumerate(((37, 29), (62, 48))):
        if index:
            parts.append("#else\n")
        parts.append(
            f"constexpr int petArtWidth = {width}, petArtHeight = {height};\n"
            f"constexpr int petIdleHeight = {height}, petIdleFeet = {height - 1}, petIdleCenterX = {width // 2};\n"
            "constexpr uint32_t idleFrameMs[15] = {" + ",".join(["100"] * 15) + "};\n"
            "const uint16_t petArt[15][petArtWidth * petArtHeight] PROGMEM = {\n"
        )
        for frame in range(15):
            parts.append("{" + ",".join(hex(p) for p in pixels(width, height, frame)) + "},\n")
        parts.append("};\n")
    parts.append("#endif\n")
    (include / "camp_tiny_rpg_art.h").write_text("".join(parts), encoding="utf-8")
    walk = pixels(36, 38)
    (include / "camp_walkers.h").write_text(
        guard + "const uint16_t walk0[][1368] PROGMEM = {\n{" +
        ",".join(map(str, walk)) + "}\n};\n", encoding="utf-8")
    # The tile decoder needs the full address range even when no card is mounted.
    size = int(re.search(r"artBytes\s*=\s*(\d+)", (include / "goblin_tiles.h").read_text()).group(1))
    (project / "goblin_camp.bin").write_bytes(bytes(size))
    for name in ("camp_backdrop.rgb565", "dungeon_backdrop.rgb565"):
        (project / name).write_bytes(bytes(120 * 240 * 2))
    ini = project / "platformio.ini"
    config = ini.read_text(encoding="utf-8")
    if config.count("  -D LOCAL_CAMP") != 2:
        raise RuntimeError("Unexpected build profile")
    if config.count("  -D KING_GAME_146") != 1:
        raise RuntimeError("Unexpected King build profile")
    config = config.replace("  -D LOCAL_CAMP", "  -D GOBLIN_SYNTHETIC_BUILD\n  -D LOCAL_CAMP")
    ini.write_text(config, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--core-dir", type=Path, help="Optional isolated PlatformIO cache directory")
    parser.add_argument("--lib-cache", type=Path, help="Optional directory of the three pinned public libraries")
    args = parser.parse_args()
    version = subprocess.check_output([sys.executable, "-m", "platformio", "--version"], text=True)
    if not re.search(rf"\b{re.escape(PIO_VERSION)}\b", version):
        raise SystemExit(f"PlatformIO Core {PIO_VERSION} is required")
    # Copy tracked source only. Private inputs and existing build caches are excluded.
    tracked = subprocess.check_output(
        ["git", "ls-files", "-z", "--", "firmware/cyd"], cwd=ROOT).decode().split("\0")
    forbidden = {"camp_tiny_rpg_art.h", "camp_walkers.h", "scout_attacks.inc",
                 "anim1_hurt.inc", "anim4_data.inc", "goblin_camp.bin",
                 "camp_backdrop.rgb565", "dungeon_backdrop.rgb565", "kaykit_camp.rgb565"}
    with tempfile.TemporaryDirectory(prefix="goblin-synthetic-") as temp:
        stage = Path(temp)
        project = stage / "firmware/cyd"
        for name in filter(None, tracked):
            relative = Path(name)
            if relative.name in forbidden:
                raise RuntimeError("Private input unexpectedly tracked: " + name)
            destination = stage / relative
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / relative, destination)
        write_fixtures(project)
        if args.lib_cache:
            for name, version in (("ArduinoJson", "7.4.2"), ("TFT_eSPI", "2.5.43"), ("WiFiManager", "2.0.17")):
                library = args.lib_cache / name
                import json
                if json.loads((library / "library.json").read_text(encoding="utf-8"))["version"] != version:
                    raise RuntimeError("Unexpected public library version: " + name)
                for target in ("camp-s3-ant", "camp-s3-cat", "camp-king-game-146"):
                    shutil.copytree(library, project / ".pio/libdeps" / target / name)
        env = os.environ.copy()
        env["PLATFORMIO_CORE_DIR"] = str(args.core_dir.resolve() if args.core_dir else stage / "pio-core")
        env["PLATFORMIO_SETTING_ENABLE_TELEMETRY"] = "no"
        env.pop("PLATFORMIO_BUILD_DIR", None)
        print("Synthetic compilation only. Images are discarded after validation.", flush=True)
        subprocess.run([sys.executable, "-m", "platformio", "run", "-d", str(project),
                        "-e", "camp-s3-ant", "-e", "camp-s3-cat", "-e", "camp-king-game-146"], env=env, check=True)


if __name__ == "__main__":
    main()
