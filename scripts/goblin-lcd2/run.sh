#!/usr/bin/env bash
# Trusted main workflow only. Never publish licensed firmware as an artifact.
set -euo pipefail
umask 077
mode=${1:?validate or deploy}
[[ "$mode" == validate || "$mode" == deploy ]] || exit 2
[[ ${SOURCE_SHA:-} =~ ^[0-9a-f]{40}$ ]] || { echo 'Use an exact lowercase source commit SHA.'; exit 2; }
if [[ "$mode" == deploy ]]; then
  [[ ${GOBLIN_LCD2_GATE_CONFIGURED:-} == yes ]] || { echo 'Required reviewer configuration has not been attested.'; exit 2; }
fi
script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
python3 -B "$script_dir/test_deploy.py"
private_root="$HOME/.local/share/goblin-lcd2"
[[ -d "$private_root/inputs" ]] || { echo 'Private LCD-2 input bundle missing; see the runbook.'; exit 2; }
[[ $(stat -c %u "$private_root") == $(id -u) && $(stat -c %a "$private_root") == 700 ]] || { echo 'Private LCD-2 root must be owned by the runner, mode 0700.'; exit 2; }
exec 9>"$private_root/run.lock"
flock -n 9 || { echo 'Another LCD-2 run is active.'; exit 2; }
work=$(mktemp -d "$private_root/build.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
# Keep all build logs local because the firmware source depends on licensed data.
log=$(mktemp "$private_root/build-log.XXXXXXXX")
repo_root=$(git -C "$script_dir" rev-parse --show-toplevel)
[[ $(git -C "$repo_root" rev-parse HEAD) == "$SOURCE_SHA" ]] || { echo 'Checkout commit differs from requested source SHA.'; exit 2; }
[[ ${GITHUB_REPOSITORY:-sphillips-1/GoblinPet} == sphillips-1/GoblinPet ]] || { echo 'Wrong deployment repository.'; exit 2; }
echo 'Staging trusted GoblinPet commit.'
mkdir -p "$work/source"
git -C "$repo_root" archive "$SOURCE_SHA" | tar -x -C "$work/source"
export PLATFORMIO_CORE_DIR="$private_root/platformio"
export PYTHONDONTWRITEBYTECODE=1
# The existing M920 Docker runner provisions build-only dependencies in an
# isolated image. No apt/sudo, host venv, secrets, or device access required.
mkdir -p "$PLATFORMIO_CORE_DIR"
builder=goblin-lcd2-builder:local
# Only the public helper source is in the Docker build context.
echo 'Provisioning isolated firmware builder.'
if ! docker build --pull --tag "$builder" "$script_dir" >>"$log" 2>&1; then
  echo 'Builder provisioning failed; check existing runner Docker access and private log.'; exit 1
fi
# Docker does not inherit host environment variables by default. Do not pass
# OTA secrets, the Docker socket, devices, or unrelated host directories.
if ! docker run --rm --init --user "$(id -u):$(id -g)" \
  --cap-drop ALL --security-opt no-new-privileges \
  --mount "type=bind,source=$work,target=/work" \
  --mount "type=bind,source=$private_root/inputs,target=/inputs,readonly" \
  --mount "type=bind,source=$PLATFORMIO_CORE_DIR,target=/platformio" \
  --mount "type=bind,source=$script_dir,target=/automation,readonly" \
  --env HOME=/work --env PLATFORMIO_CORE_DIR=/platformio --env PYTHONDONTWRITEBYTECODE=1 \
  "$builder" sh -c 'umask 077; exec python /automation/deploy.py build /work/source /inputs' >>"$log" 2>&1; then
  echo 'Build or validation failed. Inspect the private runner build log locally.'; exit 1
fi
echo 'Both LCD-2 targets built; staged card and source tests passed.'
python3 "$script_dir/deploy.py" report "$work/source"
if [[ "$mode" == deploy ]]; then
  # A queued approval must not deploy an older commit after main advances.
  # Read the private repository's main tip without exposing the token to Docker.
  python3 - <<'PY'
import json
import os
import urllib.request

expected = os.environ["SOURCE_SHA"]
token = os.environ.get("GOBLINPET_READ_TOKEN", "")
if not token:
    raise SystemExit("Missing GitHub read token; refusing deployment.")
req = urllib.request.Request(
    "https://api.github.com/repos/sphillips-1/GoblinPet/branches/main",
    headers={
        "Authorization": "Bearer " + token,
        "Accept": "application/vnd.github+json",
        "User-Agent": "GoblinPet-deploy",
    },
)
try:
    with urllib.request.urlopen(req, timeout=15) as response:
        actual = json.load(response)["commit"]["sha"]
except Exception:
    raise SystemExit("Could not verify current main; refusing deployment.")
if actual != expected:
    raise SystemExit("Main advanced since this workflow started; refusing stale deployment.")
PY
  python3 "$script_dir/deploy.py" deploy "$work/source" "$private_root"
fi
