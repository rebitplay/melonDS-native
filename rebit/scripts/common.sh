# Sourced by the build scripts.
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
jobs="${POCKET_JOBS:-3}"
revision="$(git -C "$root" rev-parse --short=12 HEAD)"
[ -z "$(git -C "$root" status --porcelain)" ] || revision="$revision-dirty"
core_flags=(-DCMAKE_BUILD_TYPE=Release -DPOCKET_CORE_REVISION="$revision" -DPOCKET_CORE_BUILD="${POCKET_CORE_BUILD:-core-dev}")
