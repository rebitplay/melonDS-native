#!/usr/bin/env bash
# Keeps the web cores' code out of this repository.
#   no-web.sh [build directory]   with a build: also every source and header that was compiled
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
banned='(^|/)(ARMJIT_WASM/|rebit_gl\.(cpp|h)$|recore_frontend\.cpp$|rebit_wfc_sock\.|libretro\.h$)'
headers='(/|^)(emscripten\.h|emscripten/(emscripten|html5|em_js|em_asm)[a-z0-9_]*\.h|wasm_simd128\.h|libretro\.h)$'
fail=0
report() { echo "no-web: $1" >&2; sed 's/^/    /' <<<"$2" >&2; fail=1; }

if found="$(git -C "$root" ls-files --cached --others --exclude-standard | grep -E "$banned")"; then
    report "files of the web core" "$found"
fi
if [ $# -gt 0 ]; then
    commands="$(find "$1" -name compile_commands.json | head -1)"
    [ -n "$commands" ] || { echo "no-web: no compile_commands.json in $1" >&2; exit 2; }
    sources="$(sed -n 's/^ *"file": "\(.*\)",\{0,1\}$/\1/p' "$commands")"
    depends="$(find "$1" -name '*.o.d' -exec cat {} + | tr -s ' \\' '\n' | sort -u)"
    [ -n "$sources" ] && [ -n "$depends" ] || { echo "no-web: nothing was compiled in $1" >&2; exit 2; }
    if found="$(printf '%s\n%s\n' "$sources" "$depends" | grep -E "$banned|$headers" | sort -u)"; then
        report "compiled into the core" "$found"
    fi
    if found="$(xargs -d '\n' grep -lE '\b(EM_JS|EM_ASM[A-Z_]*)\b' <<<"$sources")"; then
        report "JavaScript in compiled sources" "$found"
    fi
    echo "no-web: $(wc -l <<<"$sources") sources and $(wc -l <<<"$depends") files they read"
fi
[ "$fail" = 0 ] && echo "no-web: ok"
exit "$fail"
