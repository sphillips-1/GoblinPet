#!/usr/bin/env bash
# Public, hardware-free validation. No private artwork, credentials or OTA.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
for command in python3 node g++; do
  command -v "$command" >/dev/null || { echo "Missing required tool: $command" >&2; exit 1; }
done
export PYTHONPYCACHEPREFIX="$tmp/pycache"
python3 -m compileall -q firmware/cyd scripts/goblin-lcd2
python3 -B -m unittest discover -s scripts/goblin-lcd2 -p 'test_*.py'
python3 -B -m unittest discover -s tests -p 'test_lcd_console.py'
node tests/lcd_console_test.cjs
if grep -R -nE 'sphillips-1/CYD|recovery/goblin-lcd2-20261223' scripts/goblin-lcd2 .github/workflows/deploy.yml; then
  echo 'Deployment isolation check failed.' >&2
  exit 1
fi
# Explicit public test list; the animation tests needing private assets remain
# in the private build audit rather than silently passing against missing art.
for name in anim5_projectiles art_pack camp_care camp_motion encounter_packs lift local_tribe nearby wilderness; do
  g++ -std=c++17 -I firmware/cyd/include "tests/${name}_test.cpp" -o "$tmp/$name"
  "$tmp/$name"
  echo "PASS: $name"
done
# This test is compile-time static_asserts only.
g++ -std=c++17 -I firmware/cyd/include -c tests/idle_clock_test.cpp -o "$tmp/idle_clock.o"
echo 'PASS: idle_clock (compile-time)'
echo 'Public cloud checks passed. Private firmware builds and hardware acceptance are separate.'
