#!/usr/bin/env bash
# Trusted main workflow only. Never publish licensed firmware as an artifact.
set -euo pipefail
umask 077
mode=${1:?build or deploy}
[[ "$mode" == build || "$mode" == deploy ]] || exit 2
[[ ${SOURCE_SHA:-} =~ ^[0-9a-f]{40}$ ]] || { echo 'Use an exact lowercase source commit SHA.'; exit 2; }
script_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
private_root="$HOME/.local/share/goblin-lcd2"
[[ -d "$private_root" && ! -L "$private_root" ]] || { echo 'Private LCD-2 root missing; see runbook.'; exit 2; }
[[ $(stat -c %u "$private_root") == $(id -u) && $(stat -c %a "$private_root") == 700 ]] || { echo 'Private LCD-2 root must be owned by the runner, mode 0700.'; exit 2; }
repo_root=$(git -C "$script_dir" rev-parse --show-toplevel)
[[ $(git -C "$repo_root" rev-parse HEAD) == "$SOURCE_SHA" ]] || { echo 'Checkout commit differs from requested source SHA.'; exit 2; }
[[ ${GITHUB_ACTIONS:-} == true && ${GITHUB_REPOSITORY:-} == sphillips-1/GoblinPet && ${GITHUB_REF:-} == refs/heads/main ]] || { echo 'Only the trusted GoblinPet main Actions workflow may release.'; exit 2; }
if [[ "$mode" == deploy ]]; then
  exec python3 -B "$script_dir/release.py" deploy "$private_root"
fi
python3 -B -m unittest discover -s "$script_dir" -p 'test_*.py'
python3 -B "$script_dir/release.py" check-main
# Serialize access to the shared PlatformIO build cache, not independent OTA jobs.
exec 9>"$private_root/run.lock"
flock 9
python3 -B "$script_dir/release.py" check-main
if python3 -B "$script_dir/release.py" available "$private_root"; then
  python3 -B "$script_dir/release.py" identify "$private_root"
  exit 0
else
  result=$?
  [[ "$result" == 3 ]] || exit "$result"
fi
[[ ${GOBLIN_REQUIRE_EXISTING_BUNDLE:-false} != true ]] || { echo 'No existing validated main bundle; run build-only first, then approve release.'; exit 2; }
[[ -d "$private_root/inputs" ]] || { echo 'Private LCD-2 input bundle missing; see the runbook.'; exit 2; }
work=$(mktemp -d "$private_root/build.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
log=$(mktemp "$private_root/build-log.XXXXXXXX")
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
# Freeze the actual uploader along with the application binaries and console.
python3 -B "$script_dir/release.py" publish "$private_root" "$work/source" \
  "$PLATFORMIO_CORE_DIR/packages/framework-arduinoespressif32/tools/espota.py"
python3 -B "$script_dir/release.py" identify "$private_root"
