"""Private container-only King build using the existing LCD-2 input inventory."""
from pathlib import Path
import subprocess
import sys

def main(source, inputs):
    sys.path.insert(0, str(source / "scripts/goblin-lcd2"))
    import deploy

    deploy.stage_assets(source, inputs)
    subprocess.run([sys.executable, "-m", "platformio", "run", "-d", str(source / "firmware/cyd"),
                    "-e", "camp-king-game-146"], cwd=source, check=True)


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
