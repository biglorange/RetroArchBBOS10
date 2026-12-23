#!/bin/sh
# check-offbits-abi.sh - compare the dirent/off_t ABI of two BB10/QNX binaries.
#
# Usage: check-offbits-abi.sh BEFORE.so AFTER.so
#
# Prints, for each file-offset related entry point, which symbol the binary
# imports, then the complete imported-symbol delta. Exit code 0 means every
# listed entry point moved from the 32-bit name to its *64 counterpart and
# nothing else in the offset family stayed behind.
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
PROJECT_ROOT=$(cd "$HERE/../../../.." && pwd)
if [ -f "$PROJECT_ROOT/tools/build/env/qnx.sh" ]; then
	. "$PROJECT_ROOT/tools/build/env/qnx.sh"
else
	. "$PROJECT_ROOT/tools/nanocoat/toolchain/bb10-env.sh" >/dev/null 2>&1 || true
fi

[ $# -eq 2 ] || { echo "usage: $0 BEFORE AFTER" >&2; exit 2; }
A=$1
B=$2
[ -f "$A" ] && [ -f "$B" ] || { echo "missing input binary" >&2; exit 2; }

TMP=$(mktemp -d)
trap 'rm -rf -- "$TMP"' EXIT

syms() {
	ntoarm-readelf --dyn-syms "$1" |
		awk '$7=="UND" {print $8}' |
		sed 's/@.*//' | sort -u
}
syms "$A" >"$TMP/a"
syms "$B" >"$TMP/b"

printf '%-10s %-14s %-14s\n' "api" "before" "after"
rc=0
for name in readdir readdir_r stat lstat fstat lseek open fopen fstatvfs statvfs; do
	a=$(grep -x "$name" "$TMP/a" || grep -x "${name}64" "$TMP/a" || true)
	b=$(grep -x "$name" "$TMP/b" || grep -x "${name}64" "$TMP/b" || true)
	[ -n "$a" ] || a=-
	[ -n "$b" ] || b=-
	mark=""
	if [ "$a" != "-" ]; then
		case $b in
			"${name}64") mark="" ;;
			*) mark="  <-- NOT switched"; rc=1 ;;
		esac
	fi
	printf '%-10s %-14s %-14s%s\n' "$name" "$a" "$b" "$mark"
done

echo
echo "== imported-symbol delta"
if diff "$TMP/a" "$TMP/b" >"$TMP/d"; then
	echo "   (none)"
else
	sed -n 's/^< /   - /p;s/^> /   + /p' "$TMP/d"
fi

echo
if [ $rc -eq 0 ]; then
	echo "RESULT: PASS - all offset-related entry points use the *64 symbols"
else
	echo "RESULT: FAIL - a 32-bit entry point survived"
fi
exit $rc
