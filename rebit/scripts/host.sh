#!/usr/bin/env bash
# Builds the core for this machine and runs the smoke test. Says nothing about speed on a phone.
set -euo pipefail
. "$(dirname "$0")/common.sh"
out="$root/build/host"
mkdir -p "$out"
cmake -S "$root/rebit/native" -B "$out" -G "Unix Makefiles" "${core_flags[@]}" >"$out.configure.log" 2>&1 \
    || { cat "$out.configure.log" >&2; exit 1; }
nice -n 10 cmake --build "$out" -j"$jobs" >"$out.build.log" 2>&1 || { tail -40 "$out.build.log" >&2; exit 1; }
"$root/rebit/checks/no-web.sh" "$out"
find "$out" -name pocket_core_smoke -type f -exec {} \;
