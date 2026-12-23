#!/bin/sh
# build.sh - build readdir_probe twice for armle-v7 (32-bit vs 64-bit off_t).
#
# Usage: build.sh [OUTDIR]     default /tmp/opencode/raprobe
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
OUT="${1:-/tmp/opencode/raprobe}"

case "$OUT" in
	/tmp/opencode/?*) ;;
	*) echo "refusing: OUT must be under /tmp/opencode/ (got '$OUT')" >&2; exit 2 ;;
esac
mkdir -p -- "$OUT"

# shellcheck disable=SC1091
. "$ROOT/../bb10-nanocoat/toolchain/bb10-env.sh" >/dev/null

qcc -Vgcc_ntoarmv7le -O2 -Wall -std=gnu99 \
	"$HERE/readdir_probe.c" -o "$OUT/probe32"
qcc -Vgcc_ntoarmv7le -O2 -Wall -std=gnu99 -D_FILE_OFFSET_BITS=64 \
	"$HERE/readdir_probe.c" -o "$OUT/probe64"

ls -l "$OUT/probe32" "$OUT/probe64"
