"""Generate one private scout still for the SD-free King build."""
from pathlib import Path
import re
import runpy
import os

Import("env")
root = Path(env.subst("$PROJECT_DIR"))
generated = root / ".pio/king_leader.h"
generated.parent.mkdir(exist_ok=True)
generated.write_text(runpy.run_path(str(root / "king_sprite.py"))["header"](), encoding="utf-8")
source_sha = os.environ.get("GOBLIN_SOURCE_SHA", "development")
if source_sha != "development" and not re.fullmatch(r"[0-9a-f]{40}", source_sha):
    raise ValueError("GOBLIN_SOURCE_SHA must be a full lowercase Git SHA")
(root / ".pio/king_build.h").write_text(
    f'constexpr char kingSourceSha[] = "{source_sha}";\n', encoding="utf-8"
)
source = (root / "include/camp_walkers.h").read_text(encoding="utf-8")
match = re.search(r"walk0\[[^;]*?PROGMEM\s*=\s*\{(.*?)\n\};", source, re.S)
if not match:
    raise ValueError("Missing private walk0 sprite")
pixels = re.findall(r"0x[0-9a-fA-F]+|\d+", match.group(1))[:1368]
if len(pixels) != 1368:
    raise ValueError("Invalid private scout sprite")
out = root / ".pio/king_scout_still.h"
out.parent.mkdir(exist_ok=True)
out.write_text("const uint16_t stillScout[1][1368]={{" + ",".join(pixels) + "}};\n", encoding="utf-8")
