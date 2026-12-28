#!/usr/bin/env python3
"""ABOUT's QR code (src/about_qr.h): the manual's address. Run it again if that changes (pip install segno)."""
from pathlib import Path
import segno

URL = "https://rastapopolix.github.io/insular/manual/"
q = segno.make(URL, error="l", micro=False, boost_error=False)
rows = [[int(c) for c in r] for r in q.matrix]
n = len(rows)
out = ["/* made by tools/about_qr.py: a QR code of " + URL + " */", f"#define ABOUT_QR_N {n}",
       "static const uint32_t ABOUT_QR[ABOUT_QR_N] = {      /* a row each, its left module the highest bit */"]
out += ["    " + " ".join(f"0x{int(''.join(map(str, r)), 2):08X}u," for r in rows[i:i + 6]) for i in range(0, n, 6)]
out.append("};")
(Path(__file__).resolve().parent.parent / "src/about_qr.h").write_text("\n".join(out) + "\n")
print(URL, n)
