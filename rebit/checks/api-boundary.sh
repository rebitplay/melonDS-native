#!/usr/bin/env bash
# pocket_core.h stays plain C, with only pk_ names and nothing of an operating system or the web.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
header="$root/rebit/include/pocket_core.h"
echo '#include "pocket_core.h"' | "${CC:-cc}" -std=c11 -Wall -Wextra -Werror -pedantic -I"$root/rebit/include" -fsyntax-only -x c -
echo '#include "pocket_core.h"' | "${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -I"$root/rebit/include" -fsyntax-only -x c++ -
code="$(perl -0pe 's{/\*.*?\*/}{}gs' "$header")"
if grep -nE '#include' <<<"$code" | grep -vE '<std(int|def)\.h>'; then echo "api: only stdint.h and stddef.h" >&2; exit 1; fi
if grep -nE '\b(JNIEnv|jobject|ANativeWindow|AAudio\w*|EGL\w*|MTL\w*|NSObject|EMSCRIPTEN\w*|retro_\w*|md_\w*)\b' <<<"$code"; then
    echo "api: types from outside the boundary" >&2; exit 1
fi
if grep -oE '\b[a-z_][A-Za-z0-9_]* *\(' <<<"$code" | tr -d ' (' | grep -vE '^(pk_[a-z0-9_]+|visibility|defined|__attribute__|void)$'; then
    echo "api: public names start with pk_" >&2; exit 1
fi
echo "api: ok"
