#!/usr/bin/env bash
# Public, hardware-free validation. No private artwork, credentials or OTA.
set -euo pipefail
coverage_dir=''
if [[ $# != 0 ]]; then
  [[ $# == 2 && $1 == --coverage && -n $2 ]] || { echo 'Usage: validate-cloud.sh [--coverage OUTPUT_DIR]' >&2; exit 2; }
  coverage_dir=$(realpath -m -- "$2")
fi
cd "$(dirname "${BASH_SOURCE[0]}")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
for command in python3 node g++; do
  command -v "$command" >/dev/null || { echo "Missing required tool: $command" >&2; exit 1; }
done
export PYTHONPYCACHEPREFIX="$tmp/pycache"
python3 -m compileall -q firmware/cyd scripts/goblin-lcd2
python3 -B scripts/test_coverage_gate.py
python3 -B -m unittest discover -s tests -p 'test_rival_enroll.py'
python3 -B -m unittest discover -s tests -p 'test_king_canary_workflow.py'
if [[ -n $coverage_dir ]]; then
  command -v gcov >/dev/null || { echo 'Missing gcov' >&2; exit 1; }
  python3 -m coverage --version
  # Report the deployment subtree plus the two supported console modules.
  # The gate requires each production deployment module, never tests/mocks.
  export COVERAGE_FILE="$tmp/python.coverage"
  python3 -m coverage run --branch --source=scripts/goblin-lcd2,scripts/goblin-king,firmware/cyd -m unittest discover -s scripts/goblin-lcd2 -p 'test_*.py'
  python3 -m coverage run --append --branch --source=scripts/goblin-lcd2,scripts/goblin-king,firmware/cyd -m unittest discover -s scripts/goblin-king -p 'test_*.py'
  python3 -m coverage run --append --branch --source=scripts/goblin-lcd2,scripts/goblin-king,firmware/cyd -m unittest discover -s tests -p 'test_lcd_console.py'
  python3 -m coverage json --include='scripts/goblin-lcd2/*,scripts/goblin-king/*,firmware/cyd/lcd_console.py,firmware/cyd/art_pack.py' --omit='*/test_*.py' -o "$tmp/python.json"
  cpp_flags=(-O0 --coverage -fkeep-inline-functions)
else
  python3 -B -m unittest discover -s scripts/goblin-lcd2 -p 'test_*.py'
  python3 -B -m unittest discover -s scripts/goblin-king -p 'test_*.py'
  python3 -B -m unittest discover -s tests -p 'test_lcd_console.py'
  cpp_flags=()
fi
node tests/lcd_console_test.cjs
if grep -R -nE 'sphillips-1/CYD|recovery/goblin-lcd2-20261223' scripts/goblin-lcd2 .github/workflows/deploy.yml; then
  echo 'Deployment isolation check failed.' >&2
  exit 1
fi
# Explicit public test list; the animation tests needing private assets remain
# in the private build audit rather than silently passing against missing art.
for name in activity_ota anim5_projectiles art_animation_public art_pack camp_care camp_motion chieftain_activation chieftain_equipment chieftain_growth chieftain_training combat_foreground encounter_packs game_identity king_game inner_circle inner_circle_archetypes inner_circle_camp inner_circle_combat inner_circle_panel inner_circle_training lift living_world patrol_policy living_encounters living_defense living_legendary living_session living_balance local_tribe goblin_leveling nearby radio_wire rival_challenge rival_coop rival_discovery rival_envelope rival_handshake rival_hkdf rival_live rival_live_wire rival_projection rival_rally rival_rally_session rival_revision rival_runtime_policy rival_session rival_snapshot save_migration tribal_combat tribal_session warband wilderness; do
  g++ -std=c++17 "${cpp_flags[@]}" -I firmware/cyd/include "tests/${name}_test.cpp" -o "$tmp/$name"
  "$tmp/$name"
  echo "PASS: $name"
done
for flag in 0 1; do
  g++ -std=c++17 "${cpp_flags[@]}" -DGOBLIN_MULTIPLAYER_ENABLED="$flag" -I firmware/cyd/include tests/multiplayer_features_test.cpp -o "$tmp/multiplayer-$flag"
  "$tmp/multiplayer-$flag"
  echo "PASS: multiplayer flag ($flag)"
done
for profile in standard king; do
  flags=()
  if [[ $profile == king ]]; then flags=(-DKING_GAME_146); fi
  g++ -std=c++17 "${cpp_flags[@]}" "${flags[@]}" -I firmware/cyd/include tests/king_sleep_policy_test.cpp -o "$tmp/sleep-$profile"
  "$tmp/sleep-$profile"
  echo "PASS: sleep policy ($profile)"
done
g++ -std=c++17 -I tests/fixtures/king-sprite -I firmware/cyd/include tests/king_sprite_transaction_test.cpp -o "$tmp/king-sprite-transactions"
"$tmp/king-sprite-transactions"
echo 'PASS: King sprite transactions'

g++ -std=c++17 "${cpp_flags[@]}" -DKING_GAME_146 -I firmware/cyd/include tests/king_rescue_recruitment_test.cpp -o "$tmp/king-rescue-recruitment"
"$tmp/king-rescue-recruitment"
echo 'PASS: King rescue-only recruitment'
# Pure scanline renderers use synthetic fixtures outside the host-logic
# metric, as below. Instrumenting them also counts their display-only art
# dependencies. Gameplay logic remains measured by the tests above.
for name in tribal_scene warband_camp warband_combat_scene; do
  g++ -std=c++17 -I firmware/cyd/include "tests/${name}_test.cpp" -o "$tmp/$name"
  "$tmp/$name"
  echo "PASS: $name (native renderer regression)"
done

# Full scanline previews use synthetic artwork, outside the host-logic metric.
g++ -std=c++17 -I firmware/cyd/include tests/inner_circle_camp_preview.cpp -o "$tmp/inner_circle_camp_preview"
"$tmp/inner_circle_camp_preview"
echo 'PASS: inner_circle_camp_preview (native renderer regression)'
# The display renderer regression runs on synthetic rows. Keep embedded
# rendering outside the host-logic coverage metric, as for other display code.
g++ -std=c++17 -I firmware/cyd/include tests/dungeon_special_clip_test.cpp -o "$tmp/dungeon_special_clip"
"$tmp/dungeon_special_clip"
echo 'PASS: dungeon_special_clip (renderer regression)'
g++ -std=c++17 -I firmware/cyd/include tests/dungeon_spaced_combat_test.cpp -o "$tmp/dungeon_spaced_combat"
"$tmp/dungeon_spaced_combat"
echo 'PASS: dungeon_spaced_combat (renderer regression)'

g++ -std=c++17 -I firmware/cyd/include tests/chieftain_combat_scene_test.cpp -o "$tmp/chieftain_combat_scene"
"$tmp/chieftain_combat_scene"
echo 'PASS: chieftain_combat_scene (native renderer regression)'

# This test is compile-time static_asserts only; no executable coverage.
g++ -std=c++17 -I firmware/cyd/include -c tests/idle_clock_test.cpp -o "$tmp/idle_clock.o"
echo 'PASS: idle_clock (compile-time)'
if [[ -n $coverage_dir ]]; then
  mkdir -p "$tmp/gcov"
  (cd "$tmp/gcov"; gcov --json-format "$tmp"/*.gcno > "$tmp/gcov.log")
  python3 scripts/report-coverage.py --python "$tmp/python.json" --gcov-dir "$tmp/gcov" --out "$coverage_dir"
fi
echo 'Public cloud checks passed. Private firmware builds and hardware acceptance are separate.'
