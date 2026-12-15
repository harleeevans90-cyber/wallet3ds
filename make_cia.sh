#!/usr/bin/env bash
# Builds Wallet.3dsx (via make) and Wallet.cia (via bannertool + makerom).
# Requires: devkitARM + libctru (devkitPro), plus `bannertool` and `makerom` on PATH.
set -euo pipefail
cd "$(dirname "$0")"

make

bannertool makebanner -i banner.png -a audio.wav -o banner.bnr
bannertool makesmdh -s "Wallet" -l "Track money in and out" -p "Claude" -i icon.png -o icon.icn
makerom -f cia -o Wallet.cia -elf Wallet.elf -rsf cia.rsf -icon icon.icn -banner banner.bnr -exefslogo -target t

echo "Built: Wallet.3dsx  Wallet.cia"
