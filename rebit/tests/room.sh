#!/usr/bin/env bash
# room.sh file.nds out-dir [loss-percent] [outage-seconds] [frames] [first-port]
set -eu
cd "$(dirname "$0")"/../..
mkdir -p "$2"
pids=()
for seat in 0 1; do
    build/host/room_test "$1" "$seat" "${5:-1200}" "${6:-43644}" "${3:-0}" "${4:-0}" > "$2/seat$seat" &
    pids+=($!)
done
status=0
for pid in "${pids[@]}"; do wait "$pid" || status=$?; done
if ((status)); then echo "peer failed $status"; exit "$status"; fi
diff <(grep '^frame ' "$2/seat0") <(grep '^frame ' "$2/seat1")
cat "$2/seat0"
tail -1 "$2/seat1"
