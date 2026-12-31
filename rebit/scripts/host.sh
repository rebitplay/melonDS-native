#!/usr/bin/env bash
# Builds the core for this machine and tests it with a generated game (needs Node for that).
# Says nothing about speed on a phone.
set -euo pipefail
. "$(dirname "$0")/common.sh"
out="$root/build/host"
mkdir -p "$out"
cmake -S "$root/rebit/native" -B "$out" -G "Unix Makefiles" "${core_flags[@]}" >"$out.configure.log" 2>&1 \
    || { cat "$out.configure.log" >&2; exit 1; }
nice -n 10 cmake --build "$out" -j"$jobs" >"$out.build.log" 2>&1 || { tail -40 "$out.build.log" >&2; exit 1; }
"$root/rebit/checks/no-web.sh" "$out"
"$out/pocket_core_smoke"
if [ -x "$out/scheduler_test" ]; then
    "$out/scheduler_test"
    "$out/link_window_test"
fi
node "$root/rebit/tests/make-rom.mjs" "$out/test.nds"
node "$root/rebit/tests/make-rom.mjs" "$out/graphics.nds" graphics
"$out/core_test" "$out/graphics.nds" graphics
tests=()
for mode in interpreter jit no-exec no-space stall crash; do "$out/core_test" "$out/test.nds" "$mode" & tests+=($!); done
for test in "${tests[@]}"; do wait "$test"; done
