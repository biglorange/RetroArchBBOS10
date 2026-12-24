#!/bin/sh
# Build the RetroArch 1.3.6.3-ES2 BB10 frontend (single-TU griffin build)
# from the CURRENT checkout / --src tree.
#
# LFS64 is enabled by default for BB10/QNX Release builds.
# Variants:
#   release       - default production target: LFS64 ON (-D_FILE_OFFSET_BITS=64)
#   release-lfs64 - compatibility alias for release (identical flags/output)
#   off64         - legacy LFS64-on alias (same flags; legacy output path)
#   off32         - diagnostic only: LFS64 OFF (not release/BAR eligible)
#   --no-lfs64    - alias for off32 diagnostic
#   both          - off32 diagnostic + release
#
# All Git state is recorded in BUILD-INFO for audit only. Branch, commit,
# tags, dirty working tree and untracked files never block a build.
# Historical baseline commits/trees and source-diff whitelists are not gates.
#
# Usage:
#   scripts/build-retroarch-136.sh [release|release-lfs64|off64|off32|--no-lfs64|both]
#                                  [--src DIR] [--check]
#   (no variant argument defaults to release)
set -e

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
PROJECT_ROOT=$(cd "$ROOT/../.." && pwd)
export PROJECT_ROOT

LEGACY_SRC="$PROJECT_ROOT/out/archive/legacy/retroarch-136-es2"
SRC=""
VARIANT=""
CHECK_ONLY=0

usage() {
    echo "usage: $0 [release|release-lfs64|off64|off32|--no-lfs64|both] [--src DIR] [--check]" >&2
}

if [ $# -eq 0 ]; then
    VARIANT=release
else
    case "$1" in
        release|release-lfs64|off64|off32|--no-lfs64|both) VARIANT="$1"; shift ;;
        --src|--check) VARIANT=release ;;
        *) usage; exit 2 ;;
    esac
fi
while [ $# -gt 0 ]; do
    case "$1" in
        --src)
            [ $# -ge 2 ] || { usage; exit 2; }
            SRC="$2"; shift 2 ;;
        --check)
            CHECK_ONLY=1; shift ;;
        *)
            usage; exit 2 ;;
    esac
done

if [ -z "$SRC" ]; then
    case "$VARIANT" in
        release|release-lfs64) SRC="$ROOT" ;;
        *)
            if [ -d "$LEGACY_SRC" ]; then
                SRC="$LEGACY_SRC"
            else
                SRC="$ROOT"
            fi ;;
    esac
fi

if [ ! -f "$SRC/griffin/griffin.c" ]; then
    echo "!! RetroArch source not found at $SRC (missing griffin/griffin.c)" >&2
    exit 1
fi

if [ -f "$PROJECT_ROOT/tools/build/env/qnx.sh" ]; then
    . "$PROJECT_ROOT/tools/build/env/qnx.sh"
else
    . "$PROJECT_ROOT/projects/nanocoat/toolchain/bb10-env.sh" >/dev/null
fi
if ! command -v qcc >/dev/null 2>&1; then
    echo "!! qcc not found after loading QNX environment" >&2
    exit 1
fi

if [ "$CHECK_ONLY" = "1" ]; then
    case "$VARIANT" in
        release|release-lfs64) _cfg=release _lfs=yes ;;
        off64) _cfg=off64 _lfs=yes ;;
        off32|--no-lfs64) _cfg=off32 _lfs=no ;;
        both) _cfg=both _lfs=yes ;;
        *) _cfg="$VARIANT" _lfs=unknown ;;
    esac
    echo "== check only: requested=$VARIANT config=$_cfg lfs64_enabled=$_lfs source=$SRC qcc=$(command -v qcc)"
    exit 0
fi

CC="qcc"
TARGET="-Vgcc_ntoarmv7le"

DEFINES="-DHAVE_RPNG -DHAVE_LIBRETRODB -DHAVE_CHEEVOS -DHAVE_FREETYPE -DHAVE_NEON \
-DHAVE_NULLINPUT -DWANT_MINIZ -DHAVE_OPENGL -DUSING_GL20 -D__STDC_CONSTANT_MACROS \
-DHAVE_BB10 -DHAVE_EGL -DHAVE_RJPEG -DHAVE_RBMP -DHAVE_RTGA -DHAVE_DYLIB \
-DHAVE_ALSA -DRARCH_INTERNAL -DHAVE_XMB -DHAVE_SHADERPIPELINE -DHAVE_MATERIALUI \
-DHAVE_RGUI -DHAVE_MENU -DRARCH_MOBILE -DSINC_LOWER_QUALITY -DHAVE_FBO \
-DHAVE_GRIFFIN -DHAVE_LANGEXTRA -D__LIBRETRO__ -DHAVE_DYNAMIC -DHAVE_ZLIB \
-DHAVE_OPENGLES -DHAVE_OPENGLES2 -DHAVE_AL -DHAVE_THREADS -DHAVE_OVERLAY \
-DHAVE_GLSL -DHAVE_NETWORKING -D_FORTIFY_SOURCE=2"

WARN="-Wall -Wno-switch -Wno-parentheses -Wno-unused"

CODEGEN="-O2 -fstack-protector-strong -mfloat-abi=softfp -mfpu=vfpv3-d16 \
-mthumb -mlittle-endian -fPIE -frecord-gcc-switches -marm \
-mcpu=cortex-a9 -mfpu=neon -std=gnu99"

INCLUDES="-I$QNX_TARGET/usr/include/freetype2 \
-I$QNX_TARGET/../target-override/usr/include \
-I$SRC/libretro-common/include"

LIBS="-lbps -lpackageinfo -lsocket -lasound -lOpenAL -lpng -lc -lz -lscreen \
-lEGL -lGLESv2 -lfreetype -lm"

ASM_SRCS="$SRC/libretro-common/audio/conversion/float_to_s16_neon.S \
$SRC/libretro-common/audio/conversion/s16_to_float_neon.S \
$SRC/libretro-common/audio/resampler/drivers/sinc_resampler_neon.S"

ASM_FLAGS="-mcpu=cortex-a9 -marm -mfpu=neon -mfloat-abi=softfp"

git_info() {
    _repo=$1
    shift
    if ! command -v git >/dev/null 2>&1; then
        echo "unknown"
        return
    fi
    _out=$(git -C "$_repo" "$@" 2>/dev/null || true)
    if [ -z "$_out" ]; then
        echo "unknown"
    else
        printf '%s' "$_out" | tr '\n' ',' | sed 's/,*$//'
    fi
}

build_one() {
    _variant=$1
    _extra=""
    _lfs64="no"
    _lfs64_config="diagnostic-off"
    _release_eligible="no"
    _install_cores=0
    _build_type="Release"
    case "$_variant" in
        release)
            _base_out="$PROJECT_ROOT/out/tmp/retroarch-release"
            _extra="-D_FILE_OFFSET_BITS=64"
            _lfs64="yes"
            _lfs64_config="default-on"
            _release_eligible="yes"
            _install_cores=1 ;;
        off64)
            _base_out="$PROJECT_ROOT/out/tmp/retroarch-136-off64"
            _extra="-D_FILE_OFFSET_BITS=64"
            _lfs64="yes"
            _lfs64_config="legacy-lfs64-alias"
            _release_eligible="yes" ;;
        off32)
            _base_out="$PROJECT_ROOT/out/tmp/retroarch-136-off32"
            _extra=""
            _lfs64="no"
            _lfs64_config="diagnostic-off"
            _release_eligible="no" ;;
        *) echo "!! unknown variant: $_variant" >&2; return 1 ;;
    esac
    if [ "$REQUESTED_VARIANT" = "both" ]; then
        _install_cores=0
    fi

    case "$_base_out" in
        "$PROJECT_ROOT/out/tmp/retroarch-release"|"$PROJECT_ROOT/out/tmp/retroarch-136-off32"|"$PROJECT_ROOT/out/tmp/retroarch-136-off64") ;;
        *) echo "!! refusing unexpected output path: $_base_out" >&2; return 1 ;;
    esac
    if [ -e "$_base_out" ]; then
        _out="${_base_out}-$(date +%Y%m%d-%H%M%S)-$$"
    else
        _out="$_base_out"
    fi
    if [ -e "$_out" ]; then
        echo "!! refusing to overwrite existing output path: $_out" >&2
        return 1
    fi
    mkdir -p "$(dirname "$_out")" || return 1
    mkdir "$_out" || return 1
    _log="$_out/build.log"
    _lfs64_abi_check="not_applicable"

    echo "== building $_variant -> $_out"
    if [ "$_lfs64" = "yes" ]; then
        cat > "$_out/lfs64_abi_check.c" <<'EOF'
#include <sys/platform.h>
#include <sys/types.h>
typedef char bb10_lfs64_off_bits_must_be_64[(__OFF_BITS__ == 64) ? 1 : -1];
typedef char bb10_lfs64_off_t_must_be_8[(sizeof(off_t) == 8) ? 1 : -1];
EOF
        if ! $CC $TARGET -std=gnu99 $_extra -c "$_out/lfs64_abi_check.c" \
            -o "$_out/lfs64_abi_check.o" >>"$_log" 2>&1; then
            echo "LFS64 ABI check FAILED ($_variant); last errors:"
            grep -nE 'error|Error 1' "$_log" | head -20
            tail -n 15 "$_log"
            return 1
        fi
        _lfs64_abi_check="PASS (__OFF_BITS__=64, sizeof(off_t)=8)"
    fi
    if ! $CC $TARGET $WARN $INCLUDES $DEFINES $CODEGEN $_extra \
        -c "$SRC/griffin/griffin.c" -o "$_out/griffin.o" >"$_log" 2>&1; then
        echo "compile FAILED ($_variant); last errors:"
        grep -nE 'error|Error 1' "$_log" | head -20
        tail -n 15 "$_log"
        return 1
    fi

    _objs="$_out/griffin.o"
    for _s in $ASM_SRCS; do
        _o="$_out/$(basename "$_s" .S).o"
        if ! $CC $TARGET $ASM_FLAGS -c "$_s" -o "$_o" >>"$_log" 2>&1; then
            echo "asm compile FAILED ($_s); last errors:"
            grep -nE 'error|Error 1' "$_log" | head -20
            tail -n 15 "$_log"
            return 1
        fi
        _objs="$_objs $_o"
    done

    if ! $CC $TARGET -fPIE -pie -o "$_out/RetroArch" $_objs $LIBS \
        >>"$_log" 2>&1; then
        echo "link FAILED ($_variant); last errors:"
        grep -nE 'error|undefined reference' "$_log" | head -20
        tail -n 15 "$_log"
        return 1
    fi

    _src_head=$(git_info "$SRC" rev-parse HEAD)
    _src_branch=$(git_info "$SRC" rev-parse --abbrev-ref HEAD)
    _src_tags=$(git_info "$SRC" tag --points-at HEAD)
    if command -v git >/dev/null 2>&1 && git -C "$SRC" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
        _raw_status=$(git -C "$SRC" status --porcelain 2>/dev/null || true)
        if [ -n "$_raw_status" ]; then
            _src_dirty="yes"
            _src_status_count=$(printf '%s\n' "$_raw_status" | wc -l | tr -d ' ')
        else
            _src_dirty="no"
            _src_status_count="0"
        fi
    else
        _src_dirty="unknown"
        _src_status_count="unknown"
    fi

    {
        echo "requested_variant=$REQUESTED_VARIANT"
        echo "variant=$_variant"
        echo "build_type=$_build_type"
        echo "lfs64_default=yes"
        echo "lfs64_enabled=$_lfs64"
        echo "lfs64_config=$_lfs64_config"
        echo "lfs64_abi_check=$_lfs64_abi_check"
        echo "release_eligible=$_release_eligible"
        echo "bb10_version=${BB10_VERSION:-unknown}"
        if [ "$_lfs64" = "yes" ]; then
            echo "version_label=1.3.6.3-LFS64"
            echo "build_status=LOCAL-BUILD-PASS"
        fi
        echo "source=$SRC"
        echo "source_head=$_src_head"
        echo "source_branch=$_src_branch"
        echo "source_tags_at_head=$_src_tags"
        echo "source_dirty=$_src_dirty"
        echo "source_status_count=$_src_status_count"
        echo "extra_cflags=$_extra"
        echo "defines=$DEFINES"
        echo "codegen=$CODEGEN"
        echo "libs=$LIBS"
        echo "qnx_target=$QNX_TARGET"
        echo "qcc=$($CC -V 2>&1 | grep -m1 4.6.3 || true)"
    } > "$_out/BUILD-INFO.txt"

    echo "== ok: $_out/RetroArch ($(wc -c <"$_out/RetroArch") bytes)"
    if [ "$_install_cores" = "1" ]; then
        mkdir -p "$PROJECT_ROOT/out/cores"
        cp -f "$_out/RetroArch" "$PROJECT_ROOT/out/cores/RetroArch"
        cp -f "$_out/BUILD-INFO.txt" "$PROJECT_ROOT/out/cores/RetroArch.BUILD-INFO.txt"
    fi
}

REQUESTED_VARIANT="$VARIANT"
case "$VARIANT" in
    release|release-lfs64) build_one release ;;
    off64)                 build_one off64 ;;
    off32|--no-lfs64)      build_one off32 ;;
    both)                  build_one off32 && build_one release ;;
    *) usage; exit 2 ;;
esac
