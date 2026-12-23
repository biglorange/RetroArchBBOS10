#!/bin/sh
# probe-offbits-abigen.sh - show what the BB10/QNX headers do to off_t.
#
# Compiles probe_offbits.c with the real NDK for armle-v7 in both modes and
# reports, from the generated assembly, which libc symbol each source-level
# call resolves to.
#
# Usage: probe-offbits-abigen.sh [OUTDIR]   (default /tmp/opencode/offbits-abigen)
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
OUT="${1:-/tmp/opencode/offbits-abigen}"

case "$OUT" in
	/tmp/opencode/?*) ;;
	*) echo "refusing: OUT must be under /tmp/opencode/ (got '$OUT')" >&2; exit 2 ;;
esac
rm -rf -- "$OUT"
mkdir -p -- "$OUT"

. "$ROOT/bb10-nanocoat/toolchain/bb10-env.sh" >/dev/null

COMMON="-Vgcc_ntoarmv7le -O2 -std=gnu99 -Wall -fPIE"

report() {
	_tag=$1
	_extra=$2
	_asm="$OUT/$_tag.s"
	qcc $COMMON $_extra -S "$HERE/probe_offbits.c" -o "$_asm"
	printf '%-8s ' "$_tag"
	for fn in readdir stat lseek open fopen; do
		# Call targets look like "bl<TAB>readdir(PLT)" / "...readdir64(PLT)".
		sym=$(awk -v f="$fn" '$1=="bl"{ s=$2; sub(/\(.*/,"",s);
			if (s==f || s==f"64") { print s; exit } }' "$_asm")
		printf '%s->%s ' "$fn" "${sym:-none}"
	done
	echo
}

echo "== probe: $HERE/probe_offbits.c  (armle-v7, BB10 NDK)"
echo
printf '%-8s ' "mode"; echo "call targets"
report off32 ""
report off64 "-D_FILE_OFFSET_BITS=64"

echo
echo "== size/layout constants emitted by the same source"
for tag in off32 off64; do
	printf '%-8s ' "$tag"
	awk '/^probe_(off_bits|off_t_size|dirent_size|dirent_off_off|stat_size|stat_st_size):$/ \
		{ name=$0; sub(/:$/,"",name); getline v; printf "%s=%s ", name, v }' \
		"$OUT/$tag.s"
	echo
done
echo
echo "notes:"
echo "  - QNX sys/platform.h derives __OFF_BITS__ from _FILE_OFFSET_BITS."
echo "  - __OFF_BITS__=64 on a 32-bit target makes the *header* alias the"
echo "    standard names onto the *64 entry points (__ALIAS64 in dirent.h)."
echo "assembly: $OUT/{off32,off64}.s"
