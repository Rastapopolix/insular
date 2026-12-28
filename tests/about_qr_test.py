#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""ABOUT's QR code (src/about_qr.h, made by tools/about_qr.py) opens Insular's manual, not another firmware's, and is the 29 x 29
modules the page is drawn for. Where OpenCV is installed, the code is read back from the screens as the firmware draws them,
night and day (tools/screens.py)."""
import re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
URL = "https://rastapopolix.github.io/insular/manual/"
s = (ROOT / "src/about_qr.h").read_text()
n = int(re.search(r"#define ABOUT_QR_N (\d+)", s)[1])
rows = re.findall(r"0x([0-9A-F]{8})u", s)
bad = []
if f"a QR code of {URL} " not in s.splitlines()[0]:
    bad.append(f"about_qr.h's first line doesn't name {URL}")
if n != 29 or len(rows) != n:
    bad.append(f"{n} modules, {len(rows)} rows: the page is drawn for 29")
if not (ROOT / "docs/manual/index.html").exists():
    bad.append("the manual is gone: the code opens nothing")
read = 0
try:
    import cv2
except ImportError:
    cv2 = None
for f in ("about-qr.ppm", "about-qr-day.ppm"):
    p = ROOT / "build" / f
    if cv2 is None or not p.exists():
        continue
    im = cv2.imread(str(p))
    k = 960 // im.shape[0]
    got = cv2.QRCodeDetector().detectAndDecode(cv2.copyMakeBorder(im.repeat(k, 0).repeat(k, 1), 40, 40, 40, 40, cv2.BORDER_CONSTANT))[0]
    read += 1
    if got != URL:
        bad.append(f"{f} reads as {got!r}")
print("\n".join("FAIL " + b for b in bad) or f"about_qr_test: opens {URL}, read back from {read} screens")
sys.exit(bool(bad))
