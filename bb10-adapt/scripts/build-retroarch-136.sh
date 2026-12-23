#!/bin/sh
# Rebuild the RetroArch 1.3.6.3-ES2 BB10 frontend (single-TU griffin build).
#
# Variants:
#   off32         - reproduce the shipped flags (QNX __OFF_BITS__=32, readdir)
#   off64         - legacy experimental alias: off32 flags + _FILE_OFFSET_BITS=64
#   release-lfs64 - formal 1.3.6.3-LFS64 build target: baseline 79bfcb19 + P03
#                   (clean formal tree, same tree on another commit, or legacy
#                   79bfcb19 + P03), same flags as off64. Device validation is a
#                   separate gate (status: LOCAL-BUILD-PASS /
#                   DEVICE-VALIDATION-PENDING).
#   both          - off32 + off64 (legacy pair)
#
# The flag list is taken verbatim from the .GCC.command.line section of the
# shipped binary, so only the off_t width differs between the variants.
#
# Never writes into bb10-mrp/ or bb10-nanocoat/. Output stays under
# ra136-adapt/work/build/. Existing output directories (including historical
# BARs) are never deleted or overwritten; a rerun uses a fresh timestamped dir.
#
# Usage:
#   scripts/build-retroarch-136.sh <off32|off64|release-lfs64|both> [--src DIR]
#                                  [--check]
# --check validates the release-lfs64 source without applying patches or
# building; it is only accepted for release-lfs64.
# An explicit variant is required; running without arguments is an error.
set -e

# NOTE (O4): run this script with sh/bash, never from zsh. The compiler/linker
# invocations rely on POSIX word splitting of option variables; zsh does not
# split unquoted expansions and would pass them as single arguments. Output
# paths are fixed per variant and existing directories are never cleaned.

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
PROJECT_ROOT=$(cd "$ROOT/../.." && pwd)
WS="$PROJECT_ROOT"

LEGACY_SRC="$PROJECT_ROOT/out/archive/legacy/retroarch-136-es2"
BASELINE_SRC="$ROOT"
SRC=""
VARIANT=""
CHECK_ONLY=0

usage() {
	echo "usage: $0 <off32|off64|release-lfs64|both> [--src DIR] [--check]" >&2
}

if [ $# -eq 0 ]; then
	echo "!! refusing to build without an explicit variant" >&2
	usage
	exit 2
fi

case "$1" in
	off32|off64|release-lfs64|both)
		VARIANT="$1"
		shift
		;;
	*)
		usage
		exit 2
		;;
esac

while [ $# -gt 0 ]; do
	case "$1" in
		--src)
			if [ $# -lt 2 ]; then
				usage
				exit 2
			fi
			SRC="$2"
			shift 2
			;;
		--check)
			CHECK_ONLY=1
			shift
			;;
		*)
			usage
			exit 2
			;;
	esac
done

if [ "$CHECK_ONLY" = "1" ] && [ "$VARIANT" != "release-lfs64" ]; then
	echo "!! --check is only supported for release-lfs64" >&2
	exit 2
fi

if [ -z "$SRC" ]; then
	if [ "$VARIANT" = "release-lfs64" ]; then
		SRC="$BASELINE_SRC"
	else
		SRC="$LEGACY_SRC"
	fi
fi

# Public baseline for the release-lfs64 target: libretro/RetroArch PR #4389
# merge commit (2017-01-09). P03 (P03 patch, video_monitor_get_fps leading
# video_info argument) is the only source change; upstream basis is
# libretro/RetroArch@f628472 "Fix forgotten parameter of video_monitor_get_fps".
RA_LFS64_COMMIT=79bfcb19cef9a937dea337bc56dbf23a25bde2a2
RA_LFS64_TREE=4c1d83dca1d92c4f39b9198f06579d4aab0b8ba3
RA_M11_COMMIT=244c8a9ced5f22af911df64dbeb5809280172e4a
RA_M11_EXTRA_PATH=bb10-adapt
P03_PATCH_SHA=f1bb1cb5823ac2b04b45be2f9dee01e9991f7293827d946d3130c505c83f9254
LFS64_PATCH_DIR="$ROOT/bb10-adapt/patches/retroarch-136-es2-79bfcb19"

# Legacy source of the experimental off32/off64 pair: last public ShiftyAxel
# snapshot (kept unchanged for historical comparison).
RA_COMMIT=f6ebcebfea83894a6f3aff6e98e6da6a7d00b23d

if [ "$VARIANT" = "release-lfs64" ]; then
	PATCH_DIR="$LFS64_PATCH_DIR"
	FETCH_COMMIT="$RA_LFS64_COMMIT"
	_p03_file="$LFS64_PATCH_DIR/0001-P03-qnx-ctx-video-monitor-get-fps.patch"
	_p03_sha=$(sha256sum "$_p03_file" 2>/dev/null | cut -d' ' -f1)
	if [ "$_p03_sha" != "$P03_PATCH_SHA" ]; then
		echo "!! P03 patch sha256 mismatch: ${_p03_sha:-missing} != $P03_PATCH_SHA" >&2
		exit 1
	fi
	# git diff includes an abbreviated index line; compare the patch content
	# with that header normalized away.
	_p03_diff_sha=$(sed '/^index /d' "$_p03_file" | sha256sum | cut -d' ' -f1)
	if [ ! -f "$SRC/griffin/griffin.c" ]; then
		if [ "$CHECK_ONLY" = "1" ]; then
			echo "!! release-lfs64 source not found at $SRC" >&2
			exit 1
		fi
		echo "== source not found at $SRC; fetching public baseline"
		echo "   https://github.com/libretro/RetroArch.git @ $RA_LFS64_COMMIT"
		mkdir -p -- "$SRC"
		git init -q "$SRC"
		git -C "$SRC" fetch -q --depth 1 \
			https://github.com/libretro/RetroArch.git "$RA_LFS64_COMMIT"
		git -C "$SRC" checkout -q FETCH_HEAD -- .
		git -C "$SRC" update-ref refs/heads/baseline FETCH_HEAD
		git -C "$SRC" symbolic-ref HEAD refs/heads/baseline
	fi
	if ! git -C "$SRC" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
		echo "!! release-lfs64 source is not a git worktree: $SRC" >&2
		exit 1
	fi
	_src_head=$(git -C "$SRC" rev-parse HEAD 2>/dev/null || echo unknown)
	_src_tree=$(git -C "$SRC" rev-parse HEAD^{tree} 2>/dev/null || echo unknown)
	_src_status=$(git -C "$SRC" status --porcelain --ignored 2>/dev/null || true)
	_lfs64_mode=""
	_m11_diff=""
	if git -C "$SRC" merge-base --is-ancestor "$RA_M11_COMMIT" HEAD 2>/dev/null; then
		_m11_diff=$(git -C "$SRC" diff --name-only "$RA_M11_COMMIT" HEAD -- . ":(exclude)$RA_M11_EXTRA_PATH" 2>/dev/null || echo diff-error)
	fi
	if [ -z "$_src_status" ] && [ "$_m11_diff" = "" ] && \
	   git -C "$SRC" merge-base --is-ancestor "$RA_M11_COMMIT" HEAD 2>/dev/null; then
		_lfs64_mode=clean-expected
	elif [ -z "$_src_status" ] && [ "$_src_tree" = "$RA_LFS64_TREE" ]; then
		# Formal branch tree (P03 committed), or the same content tree on a
		# different commit/DAG (e.g. an equivalent remote object).
		_lfs64_mode=clean-expected
	elif [ -z "$_src_status" ] && [ "$_src_head" = "$RA_LFS64_COMMIT" ]; then
		# Legacy public baseline: P03 must apply cleanly later.
		_lfs64_mode=legacy-clean
		if ! patch -p1 -d "$SRC" --dry-run -f -s <"$_p03_file" >/dev/null 2>&1; then
			echo "!! release-lfs64 legacy baseline cannot apply P03" >&2
			exit 1
		fi
	elif [ "$_src_head" = "$RA_LFS64_COMMIT" ]; then
		# Legacy rerun: only an unstaged P03 change (and nothing staged or
		# untracked) is accepted.
		_pre_sha=$(git -C "$SRC" diff | sed '/^index /d' | sha256sum | cut -d' ' -f1)
		_pre_staged=$(git -C "$SRC" diff --cached --name-only | wc -l | tr -d ' ')
		if [ "$_src_status" = " M gfx/drivers_context/qnx_ctx.c" ] && \
		   [ "$_pre_staged" = "0" ] && [ "$_pre_sha" = "$_p03_diff_sha" ]; then
			_lfs64_mode=legacy-patched
		else
			echo "!! release-lfs64 legacy source has unexpected staged/unstaged changes" >&2
			exit 1
		fi
	else
		echo "!! release-lfs64 source is not the verified tree or legacy baseline:" >&2
		echo "   HEAD $_src_head tree $_src_tree" >&2
		echo "   expected clean tree $RA_LFS64_TREE or legacy baseline $RA_LFS64_COMMIT + P03" >&2
		exit 1
	fi
	echo "== release-lfs64 source precheck: mode=$_lfs64_mode head=$_src_head tree=$_src_tree"
else
	PATCH_DIR="$ROOT/bb10-adapt/patches/retroarch-136-es2"
	FETCH_COMMIT="$RA_COMMIT"
fi

if [ ! -f "$SRC/griffin/griffin.c" ]; then
	echo "== source not found at $SRC; fetching upstream"
	echo "   https://github.com/ShiftyAxel/RetroArch.git @ $RA_COMMIT"
	mkdir -p -- "$(dirname "$SRC")"
	git clone --quiet https://github.com/ShiftyAxel/RetroArch.git "$SRC"
	git -C "$SRC" checkout --quiet "$RA_COMMIT"
fi

# Build-enablement patches (QNX header incompatibilities, no behaviour change).
# SKIP_PATCHES=1 is for diagnostic trees that already carry extra edits.
if [ "$CHECK_ONLY" = "1" ]; then
	if [ "${_lfs64_mode:-}" = "legacy-clean" ]; then
		echo "== check: legacy baseline + P03 would be applied"
	else
		echo "== check: P03 already verified"
	fi
else
	for p in ${SKIP_PATCHES:+} "$PATCH_DIR"/*.patch; do
		[ "${SKIP_PATCHES:-0}" = "1" ] && break
		[ -f "$p" ] || continue
		if patch -p1 -d "$SRC" --dry-run --reverse -f -s <"$p" >/dev/null 2>&1; then
			echo "== patch already applied: $(basename "$p")"
		elif patch -p1 -d "$SRC" --dry-run -f -s <"$p" >/dev/null 2>&1; then
			patch -p1 -d "$SRC" -f -s <"$p"
			echo "== applied patch: $(basename "$p")"
		else
			echo "!! patch does not apply: $(basename "$p")" >&2
			exit 1
		fi
	done
fi

if [ "$VARIANT" = "release-lfs64" ]; then
	_post_head=$(git -C "$SRC" rev-parse HEAD 2>/dev/null || echo unknown)
	_post_tree=$(git -C "$SRC" rev-parse HEAD^{tree} 2>/dev/null || echo unknown)
	_post_status=$(git -C "$SRC" status --porcelain --ignored 2>/dev/null || true)
	if [ "$_lfs64_mode" = "clean-expected" ]; then
		if [ -n "$_post_status" ]; then
			echo "!! release-lfs64 clean source changed unexpectedly" >&2
			exit 1
		fi
		if [ "$_post_tree" != "$RA_LFS64_TREE" ]; then
			if git -C "$SRC" merge-base --is-ancestor "$RA_M11_COMMIT" HEAD 2>/dev/null; then
				_m11_diff_post=$(git -C "$SRC" diff --name-only "$RA_M11_COMMIT" HEAD -- . ":(exclude)$RA_M11_EXTRA_PATH" 2>/dev/null || echo diff-error)
				if [ -n "$_m11_diff_post" ]; then
					echo "!! release-lfs64 source differs from verified M11 outside $RA_M11_EXTRA_PATH" >&2
					exit 1
				fi
				echo "== verified release-lfs64 M11 source: HEAD $_post_head (only $RA_M11_EXTRA_PATH added on top of $RA_M11_COMMIT)"
			else
				echo "!! release-lfs64 clean source changed unexpectedly" >&2
				exit 1
			fi
		else
			echo "== verified release-lfs64 source: clean tree $RA_LFS64_TREE (HEAD $_post_head)"
		fi
	elif [ "$_lfs64_mode" = "legacy-clean" ] && [ "$CHECK_ONLY" = "1" ]; then
		echo "== verified release-lfs64 source (check): $RA_LFS64_COMMIT + P03"
	else
		_applied_sha=$(git -C "$SRC" diff | sed '/^index /d' | sha256sum | cut -d' ' -f1)
		_status_count=$(git -C "$SRC" status --porcelain | wc -l | tr -d ' ')
		_staged_count=$(git -C "$SRC" diff --cached --name-only | wc -l | tr -d ' ')
		if [ "$_post_head" != "$RA_LFS64_COMMIT" ] || \
		   [ "$_applied_sha" != "$_p03_diff_sha" ] || \
		   [ "$_status_count" != "1" ] || [ "$_staged_count" != "0" ]; then
			echo "!! applied tree diff sha256 mismatch or unexpected status" >&2
			echo "   sha=$_applied_sha status_count=$_status_count staged=$_staged_count" >&2
			exit 1
		fi
		echo "== verified release-lfs64 source: $RA_LFS64_COMMIT + P03 ($_applied_sha)"
	fi
fi

if [ "$CHECK_ONLY" = "1" ]; then
	echo "== check only: release-lfs64 source validation passed"
	exit 0
fi

# shellcheck disable=SC1091
if [ -f "$PROJECT_ROOT/tools/build/env/qnx.sh" ]; then
	. "$PROJECT_ROOT/tools/build/env/qnx.sh"
else
	. "$PROJECT_ROOT/projects/nanocoat/toolchain/bb10-env.sh" >/dev/null
fi

CC="qcc"
TARGET="-Vgcc_ntoarmv7le"

# Verbatim from the shipped binary's .GCC.command.line (minus the Windows
# include paths, which qcc supplies from $QNX_TARGET).
DEFINES="-DHAVE_RPNG -DHAVE_LIBRETRODB -DHAVE_CHEEVOS -DHAVE_FREETYPE -DHAVE_NEON \
-DHAVE_NULLINPUT -DWANT_MINIZ -DHAVE_OPENGL -DUSING_GL20 -D__STDC_CONSTANT_MACROS \
-DHAVE_BB10 -DHAVE_EGL -DHAVE_RJPEG -DHAVE_RBMP -DHAVE_RTGA -DHAVE_DYLIB \
-DHAVE_ALSA -DRARCH_INTERNAL -DHAVE_XMB -DHAVE_SHADERPIPELINE -DHAVE_MATERIALUI \
-DHAVE_RGUI -DHAVE_MENU -DRARCH_MOBILE -DSINC_LOWER_QUALITY -DHAVE_FBO \
-DHAVE_GRIFFIN -DHAVE_LANGEXTRA -D__LIBRETRO__ -DHAVE_DYNAMIC -DHAVE_ZLIB \
-DHAVE_OPENGLES -DHAVE_OPENGLES2 -DHAVE_AL -DHAVE_THREADS -DHAVE_OVERLAY \
-DHAVE_GLSL -DHAVE_NETWORKING -D_FORTIFY_SOURCE=2"

WARN="-Wall -Wno-switch -Wno-parentheses -Wno-unused"

# The shipped build used -nostdinc with explicit -isystem paths (QCC IDE
# artifact); qcc's own default include search path points at the same
# $QNX_TARGET headers, so those two switches are dropped here.
CODEGEN="-O2 -fstack-protector-strong -mfloat-abi=softfp -mfpu=vfpv3-d16 \
-mthumb -mlittle-endian -fPIE -frecord-gcc-switches -marm \
-mcpu=cortex-a9 -mfpu=neon -std=gnu99"

INCLUDES="-I$QNX_TARGET/usr/include/freetype2 \
-I$QNX_TARGET/../target-override/usr/include \
-I$SRC/libretro-common/include"

LIBS="-lbps -lpackageinfo -lsocket -lasound -lOpenAL -lpng -lc -lz -lscreen \
-lEGL -lGLESv2 -lfreetype -lm"

# NEON asm objects the shipped QCC project compiled separately (HAVE_NEON).
ASM_SRCS="$SRC/libretro-common/audio/conversion/float_to_s16_neon.S \
$SRC/libretro-common/audio/conversion/s16_to_float_neon.S \
$SRC/libretro-common/audio/resampler/drivers/sinc_resampler_neon.S"

ASM_FLAGS="-mcpu=cortex-a9 -marm -mfpu=neon -mfloat-abi=softfp"

build_one() {
	_variant=$1
	_extra=""
	case "$_variant" in
		off32)
			_base_out="$PROJECT_ROOT/out/tmp/retroarch-136-off32"
			;;
		off64)
			_base_out="$PROJECT_ROOT/out/tmp/retroarch-136-off64"
			_extra="-D_FILE_OFFSET_BITS=64"
			;;
		release-lfs64)
			_base_out="$PROJECT_ROOT/out/tmp/retroarch-release-lfs64"
			_extra="-D_FILE_OFFSET_BITS=64"
			;;
		*)
			echo "!! unknown variant: $_variant" >&2
			return 1
			;;
	esac
	if [ -n "$_extra" ]; then
		# QNX derives __OFF_BITS__ from _FILE_OFFSET_BITS (sys/platform.h).
		# __OFF_BITS__=64 on a 32-bit target turns the standard names into
		# aliases for the *64 symbols (readdir64/stat64/lseek64/fopen64/...).
		:
	fi

	# Output validation: only the three known variant locations are used as
	# bases. Existing directories (historical builds/BARs) are never cleaned
	# or overwritten; a rerun gets a fresh timestamped sibling.
	case "$_base_out" in
		"$PROJECT_ROOT/out/tmp/retroarch-136-off32"|"$PROJECT_ROOT/out/tmp/retroarch-136-off64"|"$PROJECT_ROOT/out/tmp/retroarch-release-lfs64") ;;
		*)
			echo "!! refusing unexpected output path: $_base_out" >&2
			return 1
			;;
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
	if ! mkdir "$_out"; then
		echo "!! refusing to reuse existing output path: $_out" >&2
		return 1
	fi
	_log="$_out/build.log"

	echo "== building $_variant -> $_out"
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

	# Provenance must come from the actual tree, not from a script constant:
	# the same script builds the public baseline (79bfcb19 + P03) and the
	# experimental variants, so a hard-coded commit label is wrong.
	_src_head=$(git -C "$SRC" rev-parse HEAD 2>/dev/null || echo unknown)
	_src_status=$(git -C "$SRC" status --porcelain 2>/dev/null | wc -l | tr -d ' ')
	_src_diff_sha=$(git -C "$SRC" diff 2>/dev/null | sha256sum | cut -d' ' -f1)
	_patch_sha=$(cat "$PATCH_DIR"/*.patch 2>/dev/null \
		| sha256sum | cut -d' ' -f1)

	{
		echo "variant=$_variant"
		if [ "$_variant" = "release-lfs64" ]; then
			echo "version_label=1.3.6.3-LFS64"
			echo "build_status=LOCAL-BUILD-PASS / DEVICE-VALIDATION-PENDING"
		fi
		echo "source=$(cd "$SRC" && pwd)"
		echo "source_head=$_src_head"
		echo "source_dirty=$([ "$_src_status" = "0" ] && echo no || echo yes)"
		echo "source_status_count=$_src_status"
		echo "source_diff_sha256=$_src_diff_sha"
		echo "upstream_commit=$_src_head"
		echo "fetch_commit_if_cloned=$FETCH_COMMIT"
		echo "patch_dir=$(basename "$PATCH_DIR")"
		echo "patch_dir_sha256=${_patch_sha:-unavailable}"
		echo "extra_cflags=$_extra"
		echo "defines=$DEFINES"
		echo "codegen=$CODEGEN"
		echo "libs=$LIBS"
		echo "qnx_target=$QNX_TARGET"
		echo "qcc=$($CC -V 2>&1 | grep -m1 4.6.3 || true)"
	} > "$_out/BUILD-INFO.txt"

	echo "== ok: $_out/RetroArch ($(wc -c <"$_out/RetroArch") bytes)"
	if [ "$_variant" = "release-lfs64" ]; then
		mkdir -p "$PROJECT_ROOT/out/cores"
		cp -f "$_out/RetroArch" "$PROJECT_ROOT/out/cores/RetroArch"
		cp -f "$_out/BUILD-INFO.txt" "$PROJECT_ROOT/out/cores/RetroArch.BUILD-INFO.txt"
	fi
}

case "$VARIANT" in
	off32)         build_one off32 ;;
	off64)         build_one off64 ;;
	release-lfs64) build_one release-lfs64 ;;
	both)          build_one off32 && build_one off64 ;;
	*) usage; exit 2 ;;
esac
