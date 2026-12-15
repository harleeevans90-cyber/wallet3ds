# Wallet for Nintendo 3DS

Track money in and out. Top screen shows your balance and history; the bottom screen shows the controls.

| Button | Action |
|---|---|
| X | Add money |
| Y | Spend money |
| Up / Down | Select a transaction |
| L / R | Page up / down |
| SELECT (twice) | Delete the selected transaction |
| START | Quit |

Data is saved to `sdmc:/3ds/Wallet/wallet.dat` on the SD card.

## Build

1. Install devkitPro with the `3ds-dev` group (https://devkitpro.org/wiki/Getting_Started).
2. `make` builds `Wallet.3dsx` (copy to `SD:/3ds/` and launch from the Homebrew Launcher).
3. For a `.cia` (installable with FBI), also install `bannertool` and `makerom`, then run `./make_cia.sh`.

## Install via QR code

Host `Wallet.cia` at any direct-download URL, turn that URL into a QR code, then in FBI choose
Remote Install > Scan QR Code and scan it. `make_qr.py` does the QR step:

    pip install qrcode pillow
    python3 make_qr.py https://example.com/Wallet.cia
