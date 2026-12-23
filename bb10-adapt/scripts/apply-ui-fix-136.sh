#!/bin/sh
# One-shot UI fix for RetroArch 1.3.6.3-ES2 on BB10:
#   * install the full GB18030 font as MaterialUI's glui/font.ttf
#   * install the cleaned main config and per-core configs in the real
#     config directory (shared/misc/retroarch, not appdata/data)
#   * ensure the configs are writable so RetroArch can save changes
#   * kill a suspended RetroArch process so the next start is cold
#
# Usage:
#   ./apply-ui-fix-136.sh --check
#   ./apply-ui-fix-136.sh --apply
#
set -eu

HOST="${Q10_HOST:-}"
USER="${Q10_USER:-root}"
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_ROOT=$(CDPATH= cd -- "$HERE/../../../.." && pwd)
KEY="${Q10_KEY:-$PROJECT_ROOT/q10-root/keys/id_rsa.ppk}"
HOSTKEY="${Q10_HOSTKEY:-SHA256:OiFtjdurVikFuGGihdplNqdJhjxvKFQSNNigSVB0szU}"
APP_ID="com.RetroArch.gYABgCVlRf6IPt9rEjoC.3ISxas"
APP_DATA="/accounts/1000/appdata/$APP_ID/data"
CONFIG_DIR="${Q10_CONFIG_DIR:-/accounts/1000/shared/misc/retroarch}"
FONT_SRC="/base/usr/fonts/font_repository/monotype/MHeiM.GB18030_200910.ttf"
GLUI_FONT="$APP_DATA/assets/glui/font.ttf"

die() { echo "apply-ui-fix-136: $*" >&2; exit 1; }
remote() { plink -ssh -batch -hostkey "$HOSTKEY" -i "$KEY" "$USER@$HOST" "$@"; }
put() { pscp -batch -hostkey "$HOSTKEY" -i "$KEY" "$1" "$USER@$HOST:$2"; }

need_tools() {
    command -v plink >/dev/null 2>&1 || die "plink not found"
    command -v pscp >/dev/null 2>&1 || die "pscp not found"
    [ -f "$KEY" ] || die "SSH key not found: $KEY"
    for f in \
        "$PROJECT_ROOT/config/retroarch-1.3.6-misc.cfg" \
        "$PROJECT_ROOT/config/per-core/fceumm_libretro_qnx.so.cfg" \
        "$PROJECT_ROOT/config/per-core/vmrp_libretro_qnx.so.cfg" \
        "$PROJECT_ROOT/config/per-core/nano_j2me_libretro_qnx.so.cfg"; do
        [ -f "$f" ] || die "missing: $f"
    done
}

do_check() {
    need_tools
    remote "
        echo 'config dir: $CONFIG_DIR'
        ls -l '$CONFIG_DIR/retroarch.cfg' '$CONFIG_DIR'/*.so.cfg 2>&1 || true
        echo 'materialui font: $GLUI_FONT'
        ls -l '$GLUI_FONT' '$GLUI_FONT.orig' 2>&1 || true
        echo 'font source: $FONT_SRC'
        ls -l '$FONT_SRC' 2>&1 || true
        echo 'running:'
        pidin ar 2>/dev/null | awk '\$2 ~ /RetroArch/ {print \$1}' || true
    "
}

do_apply() {
    need_tools
    remote "mkdir -p '$CONFIG_DIR' '$APP_DATA/assets/glui'"
    put "$PROJECT_ROOT/config/retroarch-1.3.6-misc.cfg" "$CONFIG_DIR/retroarch.cfg"
    put "$PROJECT_ROOT/config/per-core/fceumm_libretro_qnx.so.cfg" "$CONFIG_DIR/fceumm_libretro_qnx.so.cfg"
    put "$PROJECT_ROOT/config/per-core/vmrp_libretro_qnx.so.cfg" "$CONFIG_DIR/vmrp_libretro_qnx.so.cfg"
    put "$PROJECT_ROOT/config/per-core/nano_j2me_libretro_qnx.so.cfg" "$CONFIG_DIR/nano_j2me_libretro_qnx.so.cfg"
    remote "
        set -e
        if [ -f '$GLUI_FONT' ] && [ ! -f '$GLUI_FONT.orig' ]; then cp '$GLUI_FONT' '$GLUI_FONT.orig'; fi
        cp '$FONT_SRC' '$GLUI_FONT'
        chown 89:10188 '$GLUI_FONT' 2>/dev/null || true
        chmod 0644 '$GLUI_FONT'
        chmod 0666 '$CONFIG_DIR/retroarch.cfg' '$CONFIG_DIR/fceumm_libretro_qnx.so.cfg' '$CONFIG_DIR/vmrp_libretro_qnx.so.cfg' '$CONFIG_DIR/nano_j2me_libretro_qnx.so.cfg'
        PID=\$(pidin ar 2>/dev/null | awk '\$2 ~ /RetroArch/ {print \$1; exit}')
        if [ -n \"\$PID\" ]; then kill \$PID; echo killed \$PID; fi
        echo '--- config'
        grep -e '^user_language' -e '^libretro_info_path' -e '^video_font_path' -e '^input_overlay_enable' '$CONFIG_DIR/retroarch.cfg' | grep -v next
        echo '--- font'
        ls -l '$GLUI_FONT'
    "
}

MODE=check
while [ $# -gt 0 ]; do
    case "$1" in
        --check) MODE=check ;;
        --apply) MODE=apply ;;
        -h|--help) sed -n '2,18p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *) die "unknown argument: $1" ;;
    esac
    shift
done

case "$MODE" in
    check) do_check ;;
    apply) do_apply ;;
esac
