#!/bin/sh
# build-cores-off64.sh - rebuild VMRP / nano_j2me with 64-bit off_t.
#
# Read-only with respect to bb10-mrp/: sources are used in place, every build
# artefact goes to ra136-adapt/work/build/<name>-off64. Neither bb10-mrp/build
# nor bb10-mrp/dist is touched, and nothing is installed.
#
# The only difference from the release cores is the added compiler flag
# -D_FILE_OFFSET_BITS=64, which on QNX turns readdir/stat/lseek/fopen/open
# into their *64 entry points and widens off_t to 64 bits.
#
# Usage: build-cores-off64.sh [vmrp|nano|both]
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
PROJECT_ROOT=$(cd "$HERE/../../../.." && pwd)
WS="$PROJECT_ROOT"
ROOT="$PROJECT_ROOT"
OUT="$PROJECT_ROOT/out/tmp"
WHAT="${1:-both}"

# shellcheck disable=SC1091
. "$PROJECT_ROOT/tools/build/env/qnx.sh"

build_vmrp() {
	_src="$PROJECT_ROOT/projects/mrp"
	_out="$OUT/vmrp-off64"
	echo "== vmrp -> $_out"
	rm -rf -- "$_out"
	make -C "$_src" -f Makefile.qnx.native \
		BUILD_DIR="$_out" \
		CC="qcc -D_FILE_OFFSET_BITS=64" \
		-j"$(nproc)" >"$_out.log" 2>&1 || {
			echo "vmrp build FAILED; last errors:"
			grep -nE 'error|Error [0-9]' "$_out.log" | head -20
			tail -n 15 "$_out.log"
			return 1
		}
	echo "   ok: $(wc -c <"$_out/vmrp_libretro_qnx.so") bytes"
}

build_nano() {
	_src="$PROJECT_ROOT/projects/java"
	_out="$OUT/nano-off64"
	echo "== nano_j2me -> $_out"
	rm -rf -- "$_out"
	cmake -S "$_src" -B "$_out" -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE="$PROJECT_ROOT/projects/nanocoat/toolchain/bb10-qnx.cmake" \
		-DCMAKE_BUILD_TYPE=Release \
		-DCMAKE_C_FLAGS="-Vgcc_ntoarmv7le -D_QNX_SOURCE -D_FILE_OFFSET_BITS=64" \
		-DNJ_BUILD_TESTS=OFF \
		-DNJ_BUILD_SDL2=OFF \
		-DNJ_BUILD_CLI=OFF \
		-DNJ_BUILD_LIBRETRO=ON \
		-DNJ_LIBRETRO_NO_SHUTDOWN=OFF \
		-DNJ_BUILD_POSIX_NETWORK=OFF \
		-DNJ_BUILD_WEB=OFF \
		-DNJ_BUILD_EMBEDDED_PORTS=OFF \
		-DNJ_LIBRETRO_PROFILE_TIMING=OFF \
		>"$_out.log" 2>&1 || {
			echo "nano configure FAILED; last errors:"
			tail -n 15 "$_out.log"
			return 1
		}
	cmake --build "$_out" --target nano_j2me_libretro --parallel "$(nproc)" \
		>>"$_out.log" 2>&1 || {
			echo "nano build FAILED; last errors:"
			grep -nE 'error|FAILED' "$_out.log" | head -20
			tail -n 15 "$_out.log"
			return 1
		}
	echo "   ok: $(wc -c <"$_out/libretro/nano_j2me_libretro.so") bytes"
}

case "$WHAT" in
	vmrp) build_vmrp ;;
	nano) build_nano ;;
	both) build_vmrp && build_nano ;;
	*) echo "usage: $0 [vmrp|nano|both]" >&2; exit 2 ;;
esac
