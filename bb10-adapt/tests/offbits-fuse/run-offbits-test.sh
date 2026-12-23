#!/bin/sh
# run-offbits-test.sh - behavioral reproduction of the 32-bit dirent ABI loss.
#
# Mounts a FUSE directory (real kernel, real libc) whose entries carry
# d_off cookies far above 2^32, then scans it with three builds of the same
# opendir()/readdir() loop:
#
#   scan32      32-bit ABI                   -> models the shipped BB10 frontend
#   scan32lfs   32-bit + _FILE_OFFSET_BITS=64 -> models the fixed frontend
#   scan64      64-bit reference
#
# Two passes:
#   control  cookies 3..10   (fits in 32 bits) -> every build must list 8 files
#   bigoff   cookies 2^33..  (does not fit)    -> only the 64-bit ABI may list 8
#
# Usage: run-offbits-test.sh [WORKDIR]   default /tmp/opencode/offbits
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
WORK="${1:-/tmp/opencode/offbits}"

# Safety: only ever wipe an explicit directory below /tmp/opencode/.
case "$WORK" in
	/tmp/opencode/?*) ;;
	*) echo "refusing: WORK must be under /tmp/opencode/ (got '$WORK')" >&2; exit 2 ;;
esac
MNT="$WORK/mnt"
LOG="$WORK/log"

rm -rf -- "$WORK"
mkdir -p -- "$WORK" "$MNT" "$LOG"

echo "== build"
gcc -O1 -Wall "$HERE/scan_dir.c" -o "$WORK/scan64"
gcc -O1 -Wall -m32 "$HERE/scan_dir.c" -o "$WORK/scan32"
gcc -O1 -Wall -m32 -D_FILE_OFFSET_BITS=64 "$HERE/scan_dir.c" -o "$WORK/scan32lfs"
gcc -O1 -Wall "$HERE/fuse_bigoff.c" $(pkg-config --cflags --libs fuse3) \
	-o "$WORK/fuse_bigoff"

scan_pass() {
	_pass=$1
	_bigoff=$2
	_expect32=$3        # entries scan32 must see in this pass
	rc=0

	echo
	echo "== pass $_pass (cookies from $_bigoff)"
	BIGOFF=$_bigoff "$WORK/fuse_bigoff" -f "$MNT" >"$LOG/fuse-$_pass.log" 2>&1 &
	_pid=$!
	_i=0
	while [ $_i -lt 50 ]; do
		awk -v m="$MNT" '$2==m{f=1} END{exit !f}' /proc/mounts && break
		sleep 0.1
		_i=$((_i + 1))
	done
	if ! awk -v m="$MNT" '$2==m{f=1} END{exit !f}' /proc/mounts; then
		echo "FUSE mount failed; see $LOG/fuse-$_pass.log"
		tail -n 5 "$LOG/fuse-$_pass.log"
		kill $_pid 2>/dev/null || true
		return 1
	fi

	for v in scan32 scan32lfs scan64; do
		"$WORK/$v" "$MNT" >"$LOG/$_pass-$v.txt" 2>&1 || true
		_n=$(grep -o 'entries_real=[0-9]*' "$LOG/$_pass-$v.txt" | cut -d= -f2)
		_e=$(grep -o 'last_errno=[0-9]*' "$LOG/$_pass-$v.txt" | cut -d= -f2)
		case $v in
			scan32) _want=$_expect32 ;;
			*)      _want=8 ;;
		esac
		[ "$_n" = "$_want" ] && _v=PASS || _v=FAIL
		[ "$_v" = "FAIL" ] && rc=1
		printf '   %-10s entries_real=%s errno=%s %s\n' "$v" "$_n" "$_e" "$_v"
	done

	fusermount3 -u "$MNT" 2>/dev/null || fusermount -u "$MNT" 2>/dev/null || true
	sleep 0.2
	kill $_pid 2>/dev/null || true
	wait $_pid 2>/dev/null || true
	return $rc
}

rc=0
scan_pass control 3 8           || rc=1
# Boundary: the 32-bit off_t is signed, so 2^31-1 still fits, 2^31 does not.
scan_pass edge31 0x7ffffff0 8   || rc=1
scan_pass edge31p 0x80000000 0 2>/dev/null || rc=1
scan_pass bigoff 0x200000000 0 2>/dev/null || rc=1

echo
if [ $rc -eq 0 ]; then
	echo "RESULT: PASS - 32-bit ABI loses every entry once d_off exceeds the"
	echo "        signed 31-bit range (0x7ffffff0 ok, 0x80000000 fails), and"
	echo "        32-bit + _FILE_OFFSET_BITS=64 (= readdir64) lists them all."
else
	echo "RESULT: FAIL - see $LOG"
fi
echo "logs: $LOG/<pass>-<scanner>.txt"
exit $rc
