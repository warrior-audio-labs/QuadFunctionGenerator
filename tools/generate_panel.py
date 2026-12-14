#!/usr/bin/env python3
"""Generate res/QuadFunctionGenerator.svg from frozen panel coordinates."""
import pathlib

PX_W, PX_H = 630.0, 380.0
MM_W, MM_H = 213.4, 128.5
FX, FY = MM_W / PX_W, MM_H / PX_H
ROWS = [110, 180, 250, 320]

def text(x_px, y_px, s, size=2.2, anchor="middle", bold=False, fill="#d7dde2"):
    w = ' font-weight="bold"' if bold else ""
    return (f'<text x="{x_px * FX:.2f}" y="{y_px * FY:.2f}" font-family="Arial, sans-serif" '
            f'font-size="{size}" fill="{fill}" text-anchor="{anchor}"{w}>{s}</text>')

parts = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{MM_W}mm" height="{MM_H}mm" viewBox="0 0 {MM_W} {MM_H}">',
         f'<rect width="{MM_W}" height="{MM_H}" fill="#1f2630"/>',
         f'<rect x="0.3" y="0.3" width="{MM_W - 0.6:.1f}" height="{MM_H - 0.6:.1f}" fill="none" stroke="#4a5560"/>',
         text(PX_W / 2, 16, "Quad Function Generator", size=4, bold=True, fill="#f0f0f0"),
         text(90, 18, "Clock Source"), text(180, 18, "BPM"), text(270, 18, "Clock In")]

LABELS = [(35, "Gate"), (95, "Mode"), (160, "Rise"), (215, "Rise CV"), (275, "Fall"), (330, "Fall CV"),
          (395, "Shape"), (460, "Level"), (530, "CV Out"), (590, "EOC Out")]
for e, y in enumerate(ROWS):
    parts.append(text(12, y + 4, str(e + 1), size=2.6, bold=True, fill="#f0f0f0"))
    for x, lab in LABELS:
        parts.append(text(x, y - 24, lab))

parts.append("</svg>")
out = pathlib.Path(__file__).resolve().parent.parent / "res" / "QuadFunctionGenerator.svg"
out.write_text("\n".join(parts) + "\n")
print("wrote", out)
