#!/bin/sh
# Host-only regression for BB10/QNX LFS64 default build configuration.
# Uses a fake workspace + fake qcc; never touches real outputs, BARs or Q10.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
mkdir -p /tmp/opencode
ADAPT_ROOT=$(CDPATH= cd -- "$HERE/../../.." && pwd)
SRC_SCRIPT="$ADAPT_ROOT/bb10-adapt/scripts/build-retroarch-136.sh"
[ -f "$SRC_SCRIPT" ] || { echo "missing $SRC_SCRIPT" >&2; exit 1; }

WORK=$(mktemp -d /tmp/opencode/bb10-lfs64-defaults-XXXXXX)
trap 'rm -rf "$WORK"' EXIT HUP INT TERM
WS="$WORK/ws"
FAKE_PROJECT="$WS/projects/retroarch"
mkdir -p "$FAKE_PROJECT/bb10-adapt/scripts" "$FAKE_PROJECT/griffin" \
         "$FAKE_PROJECT/libretro-common/include" \
         "$FAKE_PROJECT/libretro-common/audio/conversion" \
         "$FAKE_PROJECT/libretro-common/audio/resampler/drivers" \
         "$WS/tools/build/env" "$WS/fakebin" "$WS/fake-host" "$WS/fake-target/usr/include" \
         "$WS/fake-target/usr/include/freetype2" "$WS/fake-target/usr/lib" "$WS/fake-target/usr/bin"
cp "$SRC_SCRIPT" "$FAKE_PROJECT/bb10-adapt/scripts/build-retroarch-136.sh"
chmod +x "$FAKE_PROJECT/bb10-adapt/scripts/build-retroarch-136.sh"
SCRIPT="$FAKE_PROJECT/bb10-adapt/scripts/build-retroarch-136.sh"
: > "$FAKE_PROJECT/griffin/griffin.c"
: > "$FAKE_PROJECT/libretro-common/audio/conversion/float_to_s16_neon.S"
: > "$FAKE_PROJECT/libretro-common/audio/conversion/s16_to_float_neon.S"
: > "$FAKE_PROJECT/libretro-common/audio/resampler/drivers/sinc_resampler_neon.S"

cat > "$WS/tools/build/env/qnx.sh" <<EOF
export QNX_HOST="$WS/fake-host"
export QNX_TARGET="$WS/fake-target"
export PATH="$WS/fakebin:\$PATH"
export QCC_LOG="$WORK/qcc.log"
EOF
cat > "$WS/fakebin/qcc" <<'EOF'
#!/bin/sh
printf '%s\n' "$*" >> "$QCC_LOG"
for a in "$@"; do
    if [ "$a" = "-V" ]; then
        echo "qcc (QCC) 4.6.3 mock"
        exit 0
    fi
done
out=
prev=
for a in "$@"; do
    [ "$prev" = "-o" ] && out=$a
    prev=$a
done
if [ -n "$out" ]; then
    mkdir -p "$(dirname "$out")"
    printf 'mock-object-or-binary\n' > "$out"
fi
exit 0
EOF
chmod +x "$WS/fakebin/qcc"

PASS=0
FAIL=0
pass() { PASS=$((PASS + 1)); printf 'PASS %s\n' "$*"; }
fail() { FAIL=$((FAIL + 1)); printf 'FAIL %s\n' "$*" >&2; }
check_file_grep() {
    _file=$1; _pat=$2; _name=$3
    if grep -q "$_pat" "$_file"; then pass "$_name"; else fail "$_name (missing: $_pat)"; fi
}
check_file_nogrep() {
    _file=$1; _pat=$2; _name=$3
    if grep -q "$_pat" "$_file"; then fail "$_name (unexpected: $_pat)"; else pass "$_name"; fi
}

run_variant() {
    _tag=$1; shift
    rm -f "$WORK/qcc.log"
    _log="$WORK/run-$_tag.log"
    if ! sh "$SCRIPT" "$@" --src "$FAKE_PROJECT" > "$_log" 2>&1; then
        fail "$_tag build failed"
        sed 's/^/    /' "$_log" | tail -30 >&2
        return 1
    fi
    _builddir=$(sed -n 's/^== building [^ ]* -> //p' "$_log" | tail -1)
    [ -n "$_builddir" ] && [ -f "$_builddir/BUILD-INFO.txt" ] || {
        fail "$_tag BUILD-INFO missing"
        return 1
    }
    export LAST_BUILDDIR="$_builddir"
    export LAST_LOG="$_log"
    export LAST_QCCLOG="$WORK/qcc.log"
    return 0
}

# Diagnostic no-LFS64 build is available but never installs a production core.
if run_variant diagnostic --no-lfs64; then
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_enabled=no$' "diagnostic records lfs64_enabled=no"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_config=diagnostic-off$' "diagnostic records diagnostic-off"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^release_eligible=no$' "diagnostic is not release eligible"
    if grep 'griffin.c' "$LAST_QCCLOG" | grep -q -- '-D_FILE_OFFSET_BITS=64'; then
        fail "diagnostic griffin compile unexpectedly has LFS64 flag"
    else
        pass "diagnostic griffin compile omits LFS64 flag"
    fi
    if [ -e "$WS/out/cores/RetroArch" ]; then
        fail "diagnostic build installed out/cores/RetroArch"
    else
        pass "diagnostic build does not install production core"
    fi
fi

# Ordinary no-argument invocation is the default BB10/QNX LFS64 Release build.
if run_variant default; then
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^requested_variant=release$' "default requested variant is release"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^variant=release$' "default canonical variant is release"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_enabled=yes$' "default release enables LFS64"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_config=default-on$' "default release uses default-on LFS64"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^release_eligible=yes$' "default release is release eligible"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^extra_cflags=-D_FILE_OFFSET_BITS=64$' "default release records LFS64 cflag"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_abi_check=PASS' "default release passes ABI check"
    if grep 'griffin.c' "$LAST_QCCLOG" | grep -q -- '-D_FILE_OFFSET_BITS=64'; then
        pass "default griffin compile has LFS64 flag"
    else
        fail "default griffin compile missing LFS64 flag"
    fi
    if cmp -s "$LAST_BUILDDIR/RetroArch" "$WS/out/cores/RetroArch"; then
        pass "default release installs out/cores/RetroArch"
    else
        fail "default release did not install out/cores/RetroArch"
    fi
fi

# Explicit release is the same configuration.
if run_variant release release; then
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^requested_variant=release$' "explicit release requested variant"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_enabled=yes$' "explicit release enables LFS64"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_config=default-on$' "explicit release default-on"
fi

# release-lfs64 is a compatibility alias for release.
if run_variant release_lfs64 release-lfs64; then
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^requested_variant=release-lfs64$' "alias records requested_variant"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^variant=release$' "alias normalizes to release"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_enabled=yes$' "alias enables LFS64"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_config=default-on$' "alias uses default-on config"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^extra_cflags=-D_FILE_OFFSET_BITS=64$' "alias records LFS64 cflag"
    if grep 'griffin.c' "$LAST_QCCLOG" | grep -q -- '-D_FILE_OFFSET_BITS=64'; then
        pass "alias griffin compile has LFS64 flag"
    else
        fail "alias griffin compile missing LFS64 flag"
    fi
    if cmp -s "$LAST_BUILDDIR/RetroArch" "$WS/out/cores/RetroArch"; then
        pass "alias installs out/cores/RetroArch"
    else
        fail "alias did not install out/cores/RetroArch"
    fi
fi

# Legacy off64 alias stays LFS64-on but does not replace the release output path.
if run_variant off64 off64; then
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^requested_variant=off64$' "off64 alias requested variant"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_enabled=yes$' "off64 alias enables LFS64"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^lfs64_config=legacy-lfs64-alias$' "off64 alias legacy config"
    check_file_grep "$LAST_BUILDDIR/BUILD-INFO.txt" '^release_eligible=yes$' "off64 alias release eligible"
fi

# --check mode accepts default/release and reports LFS64 state without building.
if sh "$SCRIPT" --check --src "$FAKE_PROJECT" > "$WORK/check-default.log" 2>&1 &&
   grep -q '^== check only: requested=release config=release lfs64_enabled=yes' "$WORK/check-default.log"; then
    pass "--check default resolves release + LFS64 enabled"
else
    fail "--check default did not report release/LFS64"
fi
if sh "$SCRIPT" --no-lfs64 --check --src "$FAKE_PROJECT" > "$WORK/check-diag.log" 2>&1 &&
   grep -q '^== check only: requested=--no-lfs64 config=off32 lfs64_enabled=no' "$WORK/check-diag.log"; then
    pass "--check diagnostic --no-lfs64 reports LFS64 disabled"
else
    fail "--check diagnostic did not report off32/LFS64 disabled"
fi

# Invalid variant still rejected.
if sh "$SCRIPT" bogus --src "$FAKE_PROJECT" > "$WORK/bogus.log" 2>&1; then
    fail "invalid build variant accepted"
else
    pass "invalid build variant rejected"
fi

printf 'LFS64_DEFAULTS_TEST: %d passed, %d failed\n' "$PASS" "$FAIL"
[ "$FAIL" -eq 0 ] && echo "LFS64_DEFAULTS_PASS" && exit 0
echo "LFS64_DEFAULTS_FAIL"
exit 1
