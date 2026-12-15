#!/usr/bin/env python3
"""Make a QR code PNG for a direct-download URL (scan it with FBI > Remote Install > Scan QR Code)."""
import sys
import qrcode

if len(sys.argv) != 2 or not sys.argv[1].startswith(("http://", "https://")):
    sys.exit("usage: make_qr.py https://host/path/Wallet.cia")

img = qrcode.make(sys.argv[1], box_size=10, border=4)
img.save("wallet_qr.png")
print("Wrote wallet_qr.png for", sys.argv[1])
