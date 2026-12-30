#!/usr/bin/env bash
# Builds the core for Android and checks that nothing for the web went in.
#   rebit/scripts/android.sh [arm64-v8a|x86_64]
# The app links the core itself, with its own CMake project; this is the check of the core alone.
set -euo pipefail
. "$(dirname "$0")/common.sh"
abi="${1:-arm64-v8a}"
case "$abi" in arm64-v8a | x86_64) ;; *) echo "unknown ABI: $abi" >&2; exit 2 ;; esac
sdk="${ANDROID_HOME:-$HOME/Android/Sdk}"
ndk="${ANDROID_NDK_HOME:-$sdk/ndk/$(cat "$root/rebit/scripts/ndk-version")}"
[ -f "$ndk/build/cmake/android.toolchain.cmake" ] || { echo "Android NDK not found: $ndk" >&2; exit 1; }
out="$root/build/android-$abi"
mkdir -p "$out"
cmake -S "$root/rebit/native" -B "$out" -G "Unix Makefiles" "${core_flags[@]}" \
    -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
    -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-29 -DANDROID_STL=c++_shared >"$out.configure.log" 2>&1 \
    || { cat "$out.configure.log" >&2; exit 1; }
nice -n 10 cmake --build "$out" -j"$jobs" >"$out.build.log" 2>&1 || { tail -40 "$out.build.log" >&2; exit 1; }
"$root/rebit/checks/no-web.sh" "$out"
echo "built $out ($revision)"
