#!/usr/bin/env bash
# PocketCore.xcframework for iPhone and the simulator, interpreter only.
# NOT RUN YET: written on Linux for milestone M4, expect to fix it on the Mac.
set -euo pipefail
[ "$(uname)" = Darwin ] || { echo "ios.sh needs a Mac with Xcode" >&2; exit 2; }
. "$(dirname "$0")/common.sh"
libraries=()
for sdk in iphoneos iphonesimulator; do
    out="$root/build/ios-$sdk"
    cmake -S "$root/rebit/native" -B "$out" -G "Unix Makefiles" "${core_flags[@]}" -DPOCKET_JIT=OFF \
        -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT="$sdk" -DCMAKE_OSX_ARCHITECTURES=arm64 \
        -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0
    cmake --build "$out" --target pocket_core -j"$jobs"
    "$root/rebit/checks/no-web.sh" "$out"
    find "$out" -name '*.a' -not -path '*/CMakeFiles/*' -print0 | xargs -0 libtool -static -o "$out/libPocketCore.a"
    libraries+=(-library "$out/libPocketCore.a" -headers "$root/rebit/include")
done
rm -rf "$root/build/PocketCore.xcframework"
xcodebuild -create-xcframework "${libraries[@]}" -output "$root/build/PocketCore.xcframework"
