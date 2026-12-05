#!/usr/bin/env bash
# Takes app store screenshots of MASL Scores on each platform's emulator.
# Needs the Pebble SDK (the `pebble` command).
#
#   tools/screenshots.sh                 every platform
#   tools/screenshots.sh basalt chalk    only the platforms named
#   SETTLE=4 tools/screenshots.sh        wait longer after each launch and tap
#
# Pictures go to screenshots/<platform>/<n>-<scene>.png (ignored by git).
# The app is built with MASL_DEMO=1, which shows made-up data and cycles
# through the scenes in demo_scene() (src/c/main.c) on each tap. On exit,
# even after an error, a normal build replaces the demo one in build/.
set -euo pipefail

cd "$(dirname "$0")/.."

# Must match DEMO_SCENES and the order of the cases in demo_scene().
SCENES=(schedule standings jumbo-schedule jumbo-standings)
ALL_PLATFORMS=(basalt chalk diorite emery flint gabbro)
SETTLE="${SETTLE:-2}"

if [ "$#" -gt 0 ]; then
  PLATFORMS=("$@")
else
  PLATFORMS=("${ALL_PLATFORMS[@]}")
fi

restore_build() {
  echo "Rebuilding without MASL_DEMO..."
  pebble build >/dev/null || echo "Warning: the normal rebuild failed; don't release build/." >&2
  pebble kill >/dev/null 2>&1 || true
}
trap restore_build EXIT

echo "Building the demo..."
MASL_DEMO=1 pebble build

for platform in "${PLATFORMS[@]}"; do
  echo "== $platform =="
  out="screenshots/$platform"
  mkdir -p "$out"
  # Installing launches the app on its first scene.
  pebble install --emulator "$platform"
  sleep "$SETTLE"
  for i in "${!SCENES[@]}"; do
    file="$out/$((i + 1))-${SCENES[$i]}.png"
    pebble screenshot --no-open --emulator "$platform" "$file"
    echo "  $file"
    if [ "$i" -lt $((${#SCENES[@]} - 1)) ]; then
      pebble emu-tap --emulator "$platform"
      sleep "$SETTLE"
    fi
  done
done

echo "Done."
