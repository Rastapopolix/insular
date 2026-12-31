#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The cheat sheet, docs/cheatsheet/index.html: two printed pages, A4 or Letter, after Soft Wax's. Every page, its four knobs and the settings come from the
firmware's own tables (tests/cheat_dump.c, by tests/app_host.py), so the second page follows the firmware; the first is written in tools/cheatsheet.json: its boxes,
and which button has which pages. A page of the firmware that the json leaves out, or the other way round, stops it. --check: the sheet is as this makes it.
The same file in Rinse, Achuma, Carpincho, Insular, Strofa and Ferric."""
import html, json, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "docs/cheatsheet/index.html"
J = json.loads((ROOT / "tools/cheatsheet.json").read_text())
NONE = ("NO KNOB", "NOTHING HERE", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4", "")
e = html.escape


def dump():
    subprocess.run([sys.executable, "tests/app_host.py", "tests/cheat_dump.c", "build/cheat_dump"], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    return json.loads(subprocess.run([str(ROOT / "build/cheat_dump")], check=True, capture_output=True, text=True).stdout)


def box(b, d):
    rows = "".join(f"<tr><th>{e(a)}</th><td>{e(c)}</td></tr>\n" for a, c in b.get("rows", []))
    text = b.get("text", "").replace("@SETTINGS@", " · ".join(d["settings"]))
    return f'<div class="box"><h2>{e(b["title"])}</h2>\n' + (f"<p>{e(text)}</p>\n" if text else "") + (f"<table>\n{rows}</table>" if rows else "") + "</div>"


def page(d):
    pages, says, listed = {p[0]: tuple(p[1]) for p in d["pages"]}, {p[0]: tuple(p[2]) for p in d["pages"] if len(p) > 2}, [p for _, ps in J["groups"] for p in ps]
    if sorted(listed) != sorted(pages):
        sys.exit(f"cheat sheet: only in the firmware: {sorted(set(pages) - set(listed))}; only in tools/cheatsheet.json: {sorted(set(listed) - set(pages))}")
    groups, seen = [], {}
    for b, ps in J["groups"]:
        cells = ""
        for p in ps:
            k = ["" if x in NONE else x for x in pages[p]]
            if p in says and any(k) and (pages[p], says[p]) in seen:
                cells += f'<div class="pg"><h3><i>{e(b)}</i> {e(p)}</h3><p>As {e(seen[pages[p], says[p]])}</p></div>'
                continue
            if p in says:
                seen[pages[p], says[p]] = p
            if p in says and any(k):                    # (few pages: what each knob does too, in the words of its card)
                cells += f'<div class="pg"><h3><i>{e(b)}</i> {e(p)}</h3><ol>' + "".join(f"<li value={i + 1}><b>{e(x)}</b> {e(s)}</li>" for i, (x, s) in enumerate(zip(k, says[p])) if x) + "</ol></div>"
                continue
            cells += f'<div class="pg"><h3>{e(p)}</h3>' + ("<ol>" + "".join(f"<li>{e(x) or '&nbsp;'}</li>" for x in k) + "</ol>" if any(k) else "<p>no knobs</p>") + "</div>"
        if says:
            groups.append(cells.replace(f'<div class="pg"><h3>{e(ps[-1])}</h3><p>', f'<div class="pg"><h3><i>{e(b)}</i> {e(ps[-1])}</h3><p>'))
            continue
        groups.append(f'<section class="btn"><h2>{e(b)}</h2><div class="pgs">{cells}</div></section>')
    cols = "".join('<div class="col">' + "\n".join(box(b, d) for b in c) + "</div>\n" for c in J["columns"])
    t = TEMPLATE
    for k, v in {"@NAME@": e(J["name"]), "@TAG@": e(J["tag"]), "@INK@": J["ink"], "@URL@": e(J["url"]), "@MANUAL@": J.get("manual", "../manual/"), "@MANUAL_NAME@": J.get("manual_name", "MANUAL"),
                 "@ICON@": J["icon"], "@COLS@": cols, "@PAGES@": '<div class="says">' + "\n".join(groups) + "</div>" if says else "\n".join(groups), "@NOTE@": e(J.get("note", ""))}.items():
        t = t.replace(k, v)
    return t


TEMPLATE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>@NAME@ cheat sheet</title>
<meta name="description" content="@NAME@ on two printed pages: the buttons, the keys, what SAVE and the held buttons do, and every page's four knobs.">
<link rel="icon" href="../img/@ICON@">
<!-- Made by tools/cheatsheet.py from the firmware's tables and tools/cheatsheet.json: change those, then run it. -->
<style>
@font-face { font-family: "Tessera Mono"; font-display: block; src: url("../tessera-mono.woff") format("woff"); }
:root { --bg: #ece4d0; --ink: @INK@; --text: #1c1a14; --px: "Tessera Mono", ui-monospace, monospace; --body: ui-monospace, "SF Mono", Menlo, Consolas, "Liberation Mono", monospace; color-scheme: light; }
* { box-sizing: border-box; }
html { background: #b9b2a0; }
body { margin: 0; color: var(--text); font: 10px/1.35 var(--body); -webkit-font-smoothing: antialiased; }
a, h1, h2, h3, th, .bar button { color: var(--ink); }
.bar { max-width: 210mm; margin: 16px auto; display: flex; justify-content: space-between; gap: 16px; font: 14px/1 var(--px); }
.bar a, .bar button { font: inherit; border: 0; background: none; text-decoration: none; padding: 2px 3px; cursor: pointer; }
.bar a:hover, .bar button:hover { background: var(--ink); color: var(--bg); }
.sheet { width: 210mm; min-height: 287mm; margin: 0 auto 16px; padding: 11mm 12mm; background: var(--bg); display: flex; flex-direction: column; gap: 4mm; }
header { display: flex; justify-content: space-between; align-items: baseline; gap: 6mm; border-bottom: 2px solid var(--ink); padding-bottom: 2mm; }
h1 { font: 26px/1 var(--px); margin: 0; letter-spacing: 1px; }
header span { font: 11px/1.2 var(--px); text-align: right; }
h2 { font: 13px/1 var(--px); margin: 0 0 1.5mm; letter-spacing: 1px; }
h3 { font: 11px/1 var(--px); margin: 0 0 1mm; }
.cols { display: grid; grid-template-columns: 1fr 1fr; gap: 7mm; }
.col { display: flex; flex-direction: column; gap: 4mm; min-width: 0; }
.box { border-top: 2px dotted var(--ink); padding-top: 2mm; }
table { border-collapse: collapse; width: 100%; }
th { font: 10px/1.35 var(--px); font-weight: 400; text-align: left; vertical-align: top; width: 27mm; padding: 0.6mm 3mm 0.6mm 0; }
td { padding: 0.6mm 0; vertical-align: top; }
tr + tr th, tr + tr td { border-top: 1px dotted rgba(28, 26, 20, 0.35); }
p { margin: 0 0 1.5mm; }
.btn { border-top: 2px dotted var(--ink); padding-top: 1.8mm; display: grid; grid-template-columns: 14mm 1fr; gap: 2mm; }
.pgs { display: grid; grid-template-columns: repeat(6, 1fr); gap: 3mm 2.5mm; }
.pg ol { margin: 0; padding: 0 0 0 3.6mm; font-size: 9px; }
.pg p { font-size: 9px; margin: 0; }
.says { columns: 2; column-gap: 7mm; }
.says .pg { break-inside: avoid; border-top: 2px dotted var(--ink); padding: 1.8mm 0 3mm; }
.says h3 { font-size: 13px; margin-bottom: 1.2mm; }
.says h3 i { font-style: normal; color: var(--text); margin-right: 2mm; }
.says b { font: 10px/1.2 var(--px); color: var(--ink); }
.says .pg li { font-size: 9px; line-height: 1.3; margin-bottom: 0.4mm; }
.btn > h2 { font-size: 11px; }
.pg li::marker { font: 9px var(--px); }
.foot { margin-top: auto; font-size: 9px; display: flex; justify-content: space-between; }
@page { size: A4; margin: 0; }
@media print {
  html, .sheet { background: #fff; }
  .bar { display: none; }
  .sheet { margin: 0; break-after: page; height: 279mm; min-height: 0; padding: 9mm 12mm; }
  .sheet:last-child { break-after: auto; }
}
@media screen and (max-width: 840px) {
  .sheet { width: auto; min-height: 0; margin: 0 8px 16px; padding: 16px; }
  body { font-size: 13px; }
  th, .pg ol, .pg p { font-size: 12px; }
  .cols { grid-template-columns: 1fr; }
  .pgs { grid-template-columns: repeat(2, 1fr); }
  .says { columns: 1; }
  .says .pg li { font-size: 11px; }
  .bar { margin: 16px 8px; }
}
</style>
</head>
<body>
<nav class="bar" aria-label="Pages"><a href="../">@NAME@</a><span><button type="button" onclick="print()">PRINT</button> <a href="@MANUAL@">@MANUAL_NAME@</a></span></nav>
<div class="sheet">
<header><h1>@NAME@</h1><span>@TAG@</span></header>
<div class="cols">
@COLS@</div>
<div class="foot"><span>@URL@</span><span>GPL-3.0 · built on Tessera · 1/2</span></div>
</div>
<div class="sheet">
<header><h1>THE PAGES</h1><span>KNOB 1 · 2 · 3 · 4</span></header>
@PAGES@
<div class="foot"><span>OCT+ held, then turn a knob: its card on the FM-1. @NOTE@</span><span>2/2</span></div>
</div>
</body>
</html>
"""


def main():
    out = page(dump())
    if "--check" in sys.argv:
        if not OUT.exists() or OUT.read_text() != out:
            sys.exit("docs/cheatsheet/index.html is out of date: run python3 tools/cheatsheet.py")
        print("cheat sheet: up to date with the firmware")
        return
    OUT.parent.mkdir(parents=True, exist_ok=True)
    OUT.write_text(out)
    print(f"cheat sheet: {OUT.relative_to(ROOT)}")


main()
