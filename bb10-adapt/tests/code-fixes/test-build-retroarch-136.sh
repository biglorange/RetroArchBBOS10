#!/bin/sh
# Host-only verification matrix for build-retroarch-136.sh release-lfs64.
# Uses temporary git clones/checkouts and a fake workspace + fake qcc; never
# touches the real project repositories, historical BARs, or Q10.
set -eu

ROOT_REPO=/home/orange/Work/00_Code/01_BB10/projects/retroarch
SCRIPT=/home/orange/Work/00_Code/01_BB10/ra136-adapt/scripts/build-retroarch-136.sh
PATCH_DIR=/home/orange/Work/00_Code/01_BB10/ra136-adapt/patches/retroarch-136-es2-79bfcb19
BASE_COMMIT=79bfcb19cef9a937dea337bc56dbf23a25bde2a2
FORMAL_COMMIT=93adc9c27a333cbacbe120d8de4f9c6a2012e164
EXPECTED_TREE=4c1d83dca1d92c4f39b9198f06579d4aab0b8ba3
P03_FILE="$PATCH_DIR/0001-P03-qnx-ctx-video-monitor-get-fps.patch"

WORK=$(mktemp -d /tmp/ra-build-script-test.XXXXXX)
trap 'rm -rf "$WORK"' EXIT HUP INT TERM
PASS=0
FAIL=0
pass() { PASS=$((PASS + 1)); echo "PASS $*"; }
fail() { FAIL=$((FAIL + 1)); echo "FAIL $*"; }

# Temporary clone with its own object store; safe to create commits/checkouts.
git clone -q --shared --no-checkout "$ROOT_REPO" "$WORK/repo"
git -C "$WORK/repo" checkout -q "$FORMAL_COMMIT"
[ "$(git -C "$WORK/repo" rev-parse HEAD)" = "$FORMAL_COMMIT" ]

expect_ok() {
   name=$1; shift
   if "$@" >"$WORK/out.log" 2>&1; then
      pass "$name"
   else
      fail "$name (rc=$?)"
      sed 's/^/    /' "$WORK/out.log" | tail -20
   fi
}
expect_fail() {
   name=$1; shift
   if "$@" >"$WORK/out.log" 2>&1; then
      fail "$name (unexpected success)"
      sed 's/^/    /' "$WORK/out.log" | tail -20
   else
      pass "$name"
   fi
}

# 1. Formal branch HEAD (P03 committed, expected tree).
expect_ok "formal HEAD accepted" sh "$SCRIPT" release-lfs64 --src "$WORK/repo" --check

# 2. Same tree on a different commit/DAG.
OTHER=$(git -C "$WORK/repo" commit-tree "$EXPECTED_TREE" -m "same tree test")
git -C "$WORK/repo" checkout -q "$OTHER"
expect_ok "same tree different commit accepted" sh "$SCRIPT" release-lfs64 --src "$WORK/repo" --check
grep -q "head=$OTHER tree=$EXPECTED_TREE" "$WORK/out.log"

# 3. Staged change on the formal tree must be rejected.
git -C "$WORK/repo" checkout -q "$FORMAL_COMMIT"
echo "# staged" >> "$WORK/repo/gfx/drivers_context/qnx_ctx.c"
git -C "$WORK/repo" add gfx/drivers_context/qnx_ctx.c
expect_fail "staged change rejected" sh "$SCRIPT" release-lfs64 --src "$WORK/repo" --check
git -C "$WORK/repo" checkout -q -f "$FORMAL_COMMIT"

# 4. Untracked file on the formal tree must be rejected.
echo junk > "$WORK/repo/untracked.junk"
expect_fail "untracked file rejected" sh "$SCRIPT" release-lfs64 --src "$WORK/repo" --check
rm -f "$WORK/repo/untracked.junk"

# 4b. Ignored file must also be rejected (it could alter the build).
printf 'ignored.junk\n' >> "$WORK/repo/.git/info/exclude"
echo ignored > "$WORK/repo/ignored.junk"
expect_fail "ignored file rejected" sh "$SCRIPT" release-lfs64 --src "$WORK/repo" --check
rm -f "$WORK/repo/ignored.junk"

# 5. Legacy public baseline: --check validates without modifying source.
git -C "$WORK/repo" checkout -q "$BASE_COMMIT"
expect_ok "legacy baseline clean accepted (check)" sh "$SCRIPT" release-lfs64 --src "$WORK/repo" --check
[ -z "$(git -C "$WORK/repo" status --porcelain)" ]
pass "legacy check did not modify source"

# 6. Legacy baseline carrying only unstaged P03.
patch -p1 -d "$WORK/repo" -f -s <"$P03_FILE"
expect_ok "legacy baseline + unstaged P03 accepted" sh "$SCRIPT" release-lfs64 --src "$WORK/repo" --check

# 7. Staged P03 on legacy baseline must be rejected.
git -C "$WORK/repo" add gfx/drivers_context/qnx_ctx.c
expect_fail "legacy staged P03 rejected" sh "$SCRIPT" release-lfs64 --src "$WORK/repo" --check
git -C "$WORK/repo" checkout -q -f "$BASE_COMMIT"

# 8. Fake workspace full build: historical BAR/output directory protection.
FAKEWS="$WORK/fakews"
mkdir -p "$FAKEWS/ra136-adapt/scripts" "$FAKEWS/ra136-adapt/patches/retroarch-136-es2-79bfcb19" \
         "$FAKEWS/ra136-adapt/work/build/release-lfs64" \
         "$FAKEWS/bb10-nanocoat/toolchain" "$FAKEWS/fakebin"
cp "$SCRIPT" "$FAKEWS/ra136-adapt/scripts/build-retroarch-136.sh"
cp "$P03_FILE" "$FAKEWS/ra136-adapt/patches/retroarch-136-es2-79bfcb19/"
HIST="$FAKEWS/ra136-adapt/work/build/release-lfs64/RetroArch-1_3_6_3-ES2-LFS64-ra136-20261216.bar"
printf 'historical BAR sentinel\n' > "$HIST"
HIST_SHA=$(sha256sum "$HIST" | cut -d' ' -f1)
cat > "$FAKEWS/bb10-nanocoat/toolchain/bb10-env.sh" <<EOF
export QNX_HOST="$FAKEWS/fake-host"
export QNX_TARGET="$FAKEWS/fake-target"
export PATH="$FAKEWS/fakebin:\$PATH"
EOF
cat > "$FAKEWS/fakebin/qcc" <<'EOF'
#!/bin/sh
for a in "$@"; do
   if [ "$a" = "-V" ]; then echo "qcc: QCC 4.6.3 mock"; exit 0; fi
done
out=
prev=
for a in "$@"; do
   [ "$prev" = "-o" ] && out=$a
   prev=$a
done
[ -n "$out" ] || exit 1
mkdir -p "$(dirname "$out")"
printf 'mock-object-or-binary\n' > "$out"
exit 0
EOF
chmod +x "$FAKEWS/fakebin/qcc"
mkdir -p "$FAKEWS/fake-host" "$FAKEWS/fake-target/../target-override/usr/include" "$FAKEWS/fake-target/usr/include/freetype2" \
         "$FAKEWS/fake-target/usr/include" "$FAKEWS/fake-target/usr/lib" "$FAKEWS/fake-target/usr/bin"
# minimal source files the fake qcc does not actually compile
# Use the real temp repo checkout (same-tree commit) for the source.
git -C "$WORK/repo" checkout -q "$OTHER"
expect_ok "fake-workspace build from verified tree" sh "$FAKEWS/ra136-adapt/scripts/build-retroarch-136.sh" release-lfs64 --src "$WORK/repo"
[ -f "$HIST" ] || fail "historical BAR still exists"
[ "$(sha256sum "$HIST" | cut -d' ' -f1)" = "$HIST_SHA" ] || fail "historical BAR unchanged"
pass "historical BAR preserved"
NEWOUT=$(sed -n 's/^== building release-lfs64 -> //p' "$WORK/out.log" | tail -1)
case "$NEWOUT" in
   "$FAKEWS"/ra136-adapt/work/build/release-lfs64-*) pass "output uses timestamped sibling" ;;
   *) fail "unexpected output path: $NEWOUT" ;;
esac
[ -f "$NEWOUT/RetroArch" ] && pass "new output produced" || fail "new output missing"
grep -q '^variant=release-lfs64$' "$NEWOUT/BUILD-INFO.txt" && pass "BUILD-INFO written" || fail "BUILD-INFO missing"

# 9. Legacy clean build mode applies P03 and succeeds in the fake workspace.
git -C "$WORK/repo" checkout -q "$BASE_COMMIT"
expect_ok "fake-workspace legacy build applies P03" sh "$FAKEWS/ra136-adapt/scripts/build-retroarch-136.sh" release-lfs64 --src "$WORK/repo"
grep -q '== applied patch:' "$WORK/out.log" && pass "legacy P03 applied" || fail "legacy P03 not applied"
[ "$(git -C "$WORK/repo" status --porcelain)" = " M gfx/drivers_context/qnx_ctx.c" ] && pass "legacy tree now exactly P03" || fail "legacy tree state unexpected"

echo "== script test result: $PASS passed, $FAIL failed =="
[ "$FAIL" -eq 0 ]
