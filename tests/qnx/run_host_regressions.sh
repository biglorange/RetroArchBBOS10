#!/bin/sh
# Host-side ASan/UBSan regression tests for the QNX driver fixes.
# Compiles the real RetroArch sources with mock QNX/screen/EGL/QSA headers.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
OUT=${QNX_HOST_TEST_OUT:-/tmp/bb10-code-fixes/retroarch/host-tests}
CC=${CC:-cc}
CFLAGS="-std=gnu99 -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer"
COMMON="-I$ROOT -I$ROOT/libretro-common/include -ffunction-sections -fdata-sections -Wl,--gc-sections"
mkdir -p "$OUT"

echo "== qnx_input touch/trackpad regression =="
$CC $CFLAGS -DHAVE_BB10 $COMMON \
   -I"$ROOT/tests/qnx/input/mock" "$ROOT/tests/qnx/input/test_qnx_input.c" \
   -o "$OUT/test_qnx_input"
"$OUT/test_qnx_input"

echo "== qnx_ctx lifecycle/failure-injection regression =="
$CC $CFLAGS -DHAVE_BB10 -DHAVE_EGL -DHAVE_OPENGLES2 $COMMON \
   -I"$ROOT/tests/qnx/ctx/mock" "$ROOT/tests/qnx/ctx/test_qnx_ctx.c" \
   -o "$OUT/test_qnx_ctx"
"$OUT/test_qnx_ctx"

echo "== alsa_qsa failure/success regression =="
$CC $CFLAGS $COMMON \
   -I"$ROOT/tests/qnx/alsa_qsa/mock" "$ROOT/tests/qnx/alsa_qsa/test_alsa_qsa.c" \
   -o "$OUT/test_alsa_qsa"
"$OUT/test_alsa_qsa"

echo "== platform_qnx safe asset copy/path regression =="
$CC $CFLAGS $COMMON \
   -I"$ROOT/tests/qnx/platform_qnx/mock" "$ROOT/tests/qnx/platform_qnx/test_platform_qnx.c" \
   -o "$OUT/test_platform_qnx"
"$OUT/test_platform_qnx"

echo "== QNX_HOST_REGRESSIONS_PASS =="
