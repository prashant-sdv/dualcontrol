#!/usr/bin/env bash
# DualControl - add the binaries to an mkqnximage VM and start them at boot.
#
#   qnx/image/install_snippets.sh <mkqnximage-dir> [--arch x86_64] [--no-autostart] [--mode plain|secpol|slm]
#
# Adds a marked DualControl block to three snippet files in
# <mkqnximage-dir>/local/snippets/ (safe to run again; the block is replaced):
#   data_files.custom   puts bin/ and etc/ under /data/dualcontrol
#   post_start.custom   runs dc_start.sh at the end of boot
#   profile.custom      adds /data/dualcontrol/bin to PATH
# Then rebuild and run the image:  cd <mkqnximage-dir> && mkqnximage --build --run
set -euo pipefail

usage() { sed -n '2,10p' "$0"; exit 1; }

[[ $# -ge 1 ]] || usage
VMDIR=$(cd "$1" && pwd); shift
ARCH=x86_64
AUTOSTART=1
MODE=plain
while [[ $# -gt 0 ]]; do
    case "$1" in
        --arch)         ARCH=$2; shift 2 ;;
        --no-autostart) AUTOSTART=0; shift ;;
        --mode)         MODE=$2; shift 2 ;;
        *)              usage ;;
    esac
done

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
BUILD=$ROOT/qnx/build/$ARCH
SNIP=$VMDIR/local/snippets

for p in dc_vehicle dc_gate dc_bridge dc_say dc_sms dc_vctl dc_rogue dc_hog dc_start.sh dc_demo.sh; do
    [[ -f $BUILD/$p ]] || { echo "missing $BUILD/$p - run 'make' in qnx/ first (source qnxsdp-env.sh)"; exit 1; }
done

mkdir -p "$SNIP"

# Write our lines into mkqnximage's own *.custom snippet files, between marker
# lines, so they are always picked up and re-running this script replaces the
# old block instead of adding it twice.
put_block() {   # put_block <snippet file> <<'TEXT'
    local f="$SNIP/$1" tmp
    tmp=$(mktemp)
    touch "$f"
    sed '/^# >>> DualControl/,/^# <<< DualControl/d' "$f" > "$tmp"
    { cat "$tmp"; echo "# >>> DualControl (install_snippets.sh)"; cat; echo "# <<< DualControl"; } > "$f"
    rm -f "$tmp" "$SNIP/$1.dualcontrol"
}

# Attributes sit on the same line as each file, so they apply to that file only
# and never leak into snippets that mkqnximage adds after this one.
{
    for p in dc_vehicle dc_gate dc_bridge dc_say dc_sms dc_vctl dc_rogue dc_hog dc_start.sh dc_demo.sh; do
        echo "[uid=0 gid=0 perms=0755] dualcontrol/bin/$p=$BUILD/$p"
    done
    echo "[uid=0 gid=0 perms=0644] dualcontrol/etc/dualcontrol-slm.xml=$ROOT/qnx/slm/dualcontrol-slm.xml"
} | put_block data_files.custom

{
    echo "export PATH=\$PATH:/data/dualcontrol/bin"
    if [[ $AUTOSTART -eq 1 ]]; then
        echo "/data/dualcontrol/bin/dc_start.sh $MODE"
    else
        echo "# start by hand: /data/dualcontrol/bin/dc_start.sh $MODE"
    fi
} | put_block post_start.custom

echo 'export PATH=$PATH:/data/dualcontrol/bin' | put_block profile.custom

echo "Snippets written to $SNIP:"
ls -1 "$SNIP" | sed 's/^/  /'
echo
echo "Next:  cd $VMDIR && mkqnximage --build --run"
