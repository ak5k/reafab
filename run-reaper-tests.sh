#!/usr/bin/env bash
# Runs src/presets_test.lua in a throwaway REAPER, with the real plugins that the built-in mappings are for.
# Example: REJJ_DIR=~/ReJJ ./run-reaper-tests.sh build/windows/Debug/reaper_reafab-x64.dll --filter '<Lua pattern>'
# The other options are in common/reaper-tests/run-reaper-tests.sh.
#
# FABFILTER_DIR is the folder of the FabFilter VST3s, if it isn't the usual one.
# REJJ_DIR is a clone of https://github.com/Justin-Johnson/ReJJ, which has ReEQ and ReEQ2.
# Plugins that are missing are named and not tested. So are the FabFilter ones on macOS, where a VST3 is a folder, which
# the runner in common/ can't copy.
set -euo pipefail

folder="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
case "$(uname -s)" in
MINGW* | MSYS*) fabfilter="${FABFILTER_DIR:-/c/Program Files/Common Files/VST3/FabFilter}" ;;
Darwin) fabfilter="${FABFILTER_DIR:-/Library/Audio/Plug-Ins/VST3}" ;;
*) fabfilter="${FABFILTER_DIR:-}" ;;
esac

copies=()
missing=('ReaEQ (ReaPlugs Edition)') # a download of its own, without a usual folder
for name in 'Pro-C 2' 'Pro-C 3' Pro-DS Pro-G 'Pro-L 2' Pro-MB 'Pro-Q 3' 'Pro-Q 4'; do
    file="$fabfilter/FabFilter $name.vst3"
    if [ -f "$file" ]; then
        copies+=(--copy "$file" no-plugins) # the only folder that this REAPER scans
    else
        missing+=("$name")
    fi
done
for name in ReEQ ReEQ2; do
    if [ -f "${REJJ_DIR:-}/$name/$name.jsfx" ]; then
        copies+=(--copy "$REJJ_DIR/$name/$name.jsfx" "Effects/$name")
        for file in "$REJJ_DIR/$name/Dependencies"/*; do
            copies+=(--copy "$file" "Effects/$name/Dependencies")
        done
    else
        missing+=("$name")
    fi
done
printf 'not found as a file, so not tested: %s\n' "${missing[@]}" >&2
REAFAB_TEST_MISSING="$(printf '%s\n' "${missing[@]}")"
export REAFAB_TEST_MISSING

exec "$folder/common/reaper-tests/run-reaper-tests.sh" --script "$folder/src/presets_test.lua" --vst --timeout 120 \
    ${copies[@]+"${copies[@]}"} "$@"
