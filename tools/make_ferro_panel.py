#!/usr/bin/env python3
"""Genera el panel de Metcha Ferro (res/MetchaFerro.svg), sus componentes
(res/components/*.svg) y las posiciones (src/FerroLayout.hpp) desde una sola
tabla, para que panel y código coincidan siempre.

Uso:  python3 tools/make_ferro_panel.py              -> panel + componentes + layout
      python3 tools/make_ferro_panel.py --preview F  -> además un SVG de vista previa
"""
import math, os, re, sys, random

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import metcha_letters as M
from metcha_letters import text, line, arrow, out, svg_doc, WHITE, BG, DIM

W, H = 101.6, 128.5            # 20 HP
COL = [10.0 + i * 16.32 for i in range(6)]
G5 = [10.0 + i * 20.4 for i in range(5)]
# mismos mandos que el panel Classic (res/components/FerroPhotoKnob*.svg, de tools/photo)
KNOB_SVG = {"knobBig": "FerroPhotoKnobBig", "knobSmall": "FerroPhotoKnobSmall"}
BTN = 7.0
DISP = (7.0, 11.2, W - 14.0, 13.6)    # x, y, ancho, alto de la pantalla

# name: (kind, x, y)
LAYOUT = {
    "SOS_PARAM":       ("knobSmall", 14.0, 41.0),
    "VARI_PARAM":      ("knobBig", 50.8, 41.0),
    "ORGANIZE_PARAM":  ("knobBig", 87.6, 41.0),
    "GENE_PARAM":      ("knobBig", 22.0, 63.0),
    "SLIDE_PARAM":     ("knobBig", 50.8, 63.0),
    "MORPH_PARAM":     ("knobBig", 79.6, 63.0),
    "REC_PARAM":       ("btn",  COL[0], 79.0),
    "GENE_ATT_PARAM":  ("knobSmall", COL[1], 79.0),
    "VARI_ATT_PARAM":  ("knobSmall", COL[2], 79.0),
    "SLIDE_ATT_PARAM": ("knobSmall", COL[3], 79.0),
    "SPLICE_PARAM":    ("btn",  COL[4], 79.0),
    "SHIFT_PARAM":     ("btn",  COL[5], 79.0),
}
for n, x in zip(["SOS", "GENE", "VARI", "SLIDE", "MORPH", "ORGANIZE"], COL):
    LAYOUT[n + "_INPUT"] = ("inBox", x, 94.0)
for n, x in zip(["REC", "SPLICE", "SHIFT", "CLK", "PLAY"], G5):
    LAYOUT[n + "_INPUT"] = ("in", x, 107.6)
for n, k, x in zip(["IN_L_INPUT", "IN_R_INPUT", "EOSG_OUTPUT", "CV_OUTPUT", "OUT_L_OUTPUT", "OUT_R_OUTPUT"],
                   ["in", "in", "out", "out", "out", "out"], COL):
    LAYOUT[n] = (k, x, 121.9)


def build_panel():
    out.append(f'<rect width="{W}" height="{H}" fill="{BG}"/>')
    text("FERRO", W / 2, 7.6, 6.0, track=1.0, weight=1.4)
    x, y, w, h = DISP
    out.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="0.6" fill="#05070a" stroke="{WHITE}" stroke-width="0.4"/>')
    # knobs grandes
    text("S.O.S.", 14.0, 32.2, 4.4)
    text("VARI-SPEED", 50.8, 30.6, 4.4)
    text("ORGANIZE", 87.6, 32.2, 4.0)
    text("REV", 40.6, 49.6, 2.8, anchor="end", fill=DIM)
    text("FWD", 61.0, 49.6, 2.8, anchor="start", fill=DIM)
    arrow(41.0, 44.6, 37.4, 44.6, DIM)
    arrow(60.6, 44.6, 64.2, 44.6, DIM)
    text("GENE SIZE", 22.0, 54.4, 4.0)
    text("SLIDE", 50.8, 54.4, 4.4)
    text("MORPH", 79.6, 54.4, 4.4)
    # botones y atenuverters
    for n in ("REC", "SPLICE", "SHIFT"):
        bx = LAYOUT[n + "_PARAM"][1]
        text(n, bx, 73.4, 3.4)
        out.append(f'<rect x="{bx-BTN/2-0.8:.2f}" y="{79.0-BTN/2-0.8:.2f}" width="{BTN+1.6}" height="{BTN+1.6}" '
                   f'rx="1.2" fill="none" stroke="{WHITE}" stroke-width="0.45"/>')
    for n in ("GENE", "VARI", "SLIDE"):
        ax = LAYOUT[n + "_ATT_PARAM"][1]
        # marcas - y + del atenuverter
        line([(ax - 6.6, 82.6), (ax - 5.4, 82.6)], 0.35, DIM)
        line([(ax + 5.4, 82.6), (ax + 6.6, 82.6)], 0.35, DIM)
        line([(ax + 6.0, 82.0), (ax + 6.0, 83.2)], 0.35, DIM)
    # fila de CV
    for n, lab in zip(["SOS", "GENE", "VARI", "SLIDE", "MORPH", "ORGANIZE"],
                      ["S.O.S.", "GENE", "VARI", "SLIDE", "MORPH", "ORG"]):
        _, jx, jy = LAYOUT[n + "_INPUT"]
        text(lab, jx, 88.3, 3.0)
        out.append(f'<rect x="{jx-4.6:.2f}" y="{jy-4.6:.2f}" width="9.2" height="9.2" rx="0.3" fill="{WHITE}"/>')
    # gates
    line([(3.0, 99.5), (W - 3.0, 99.5)], 0.3, DIM)
    for n in ("REC", "SPLICE", "SHIFT", "CLK", "PLAY"):
        _, jx, jy = LAYOUT[n + "_INPUT"]
        text(n, jx, 102.5, 3.2)
    # audio y salidas
    ox0 = COL[2] - 6.6
    out.append(f'<rect x="{ox0:.2f}" y="113.2" width="{W-3.0-ox0:.2f}" height="14.5" rx="0.8" fill="none" '
               f'stroke="{WHITE}" stroke-width="0.45"/>')
    for n, lab in (("IN_L_INPUT", "IN L"), ("IN_R_INPUT", "IN R"), ("EOSG_OUTPUT", "EOSG"),
                   ("CV_OUTPUT", "CV"), ("OUT_L_OUTPUT", "OUT L"), ("OUT_R_OUTPUT", "OUT R")):
        _, jx, jy = LAYOUT[n]
        text(lab, jx, 116.5, 3.2)


def button_svgs():
    D = BTN
    frames = []
    for top, bot in (("#f4f1ea", "#d9d4c8"), ("#cfc9bd", "#bdb7aa")):
        frames.append(svg_doc(
            f'<defs><linearGradient id="b" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{top}"/>'
            f'<stop offset="1" stop-color="{bot}"/></linearGradient></defs>'
            f'<rect x="0.05" y="0.05" width="{D-0.1}" height="{D-0.1}" rx="0.8" fill="url(#b)" stroke="#8d877c" stroke-width="0.1"/>',
            D, D))
    return frames


def write(path, s):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w").write(s)
    print("escrito", os.path.relpath(path, ROOT))


def main():
    build_panel()
    body = "\n".join(out)
    write(os.path.join(ROOT, "res", "MetchaFerro.svg"), svg_doc(body, W, H))

    comp = os.path.join(ROOT, "res", "components")
    knobs = {}
    for kind, name in KNOB_SVG.items():
        fg = open(os.path.join(comp, name + ".svg")).read()
        bg = open(os.path.join(comp, name + "_bg.svg")).read()
        D = float(re.search(r'width="([0-9.]+)mm"', fg).group(1))
        knobs[kind] = (fg, bg, D)
    b0, b1 = button_svgs()
    write(os.path.join(comp, "FerroButton_0.svg"), b0)
    write(os.path.join(comp, "FerroButton_1.svg"), b1)

    hpp = ["// Generado por tools/make_ferro_panel.py: no editar a mano.", "#pragma once",
           "#include <rack.hpp>", "", "namespace ferro_layout {", ""]
    for name, (kind, x, y) in LAYOUT.items():
        hpp.append(f"static const rack::math::Vec {name} = rack::mm2px(rack::math::Vec({x:.3f}f, {y:.3f}f));")
    x, y, w, h = DISP
    hpp += ["", f"static const rack::math::Vec DISPLAY_POS = rack::mm2px(rack::math::Vec({x + 0.5:.3f}f, {y + 0.5:.3f}f));",
            f"static const rack::math::Vec DISPLAY_SIZE = rack::mm2px(rack::math::Vec({w - 1.0:.3f}f, {h - 1.0:.3f}f));",
            f"static const rack::math::Vec BUTTON_LIGHT = rack::mm2px(rack::math::Vec(4.0f, 4.0f));",
            "", "} // namespace ferro_layout", ""]
    write(os.path.join(ROOT, "src", "FerroLayout.hpp"), "\n".join(hpp))

    if "--preview" in sys.argv:
        dst = sys.argv[sys.argv.index("--preview") + 1]
        inner = lambda d: re.sub(r'^.*?<svg[^>]*>|</svg>\s*$', "", d, flags=re.S)
        prev = [body]
        x, y, w, h = DISP
        random.seed(3)
        for i in range(220):
            t = i / 220
            a = 0.25 + 0.75 * abs(math.sin(t * 9.3)) * (0.6 + 0.4 * random.random())
            px, hh = x + 1 + t * (w - 2), a * (h / 2 - 1.6)
            prev.append(f'<line x1="{px:.2f}" y1="{y+h/2-hh:.2f}" x2="{px:.2f}" y2="{y+h/2+hh:.2f}" stroke="#d8c39a" stroke-width="0.3"/>')
        for sx in (0.22, 0.41, 0.63, 0.84):
            X = x + 1 + sx * (w - 2)
            prev.append(f'<line x1="{X:.2f}" y1="{y+0.6}" x2="{X:.2f}" y2="{y+h-0.6}" stroke="#ffffff" stroke-width="0.35" stroke-dasharray="0.8 0.6"/>')
        X0, X1 = x + 1 + 0.41 * (w - 2), x + 1 + 0.63 * (w - 2)
        prev.append(f'<rect x="{X0:.2f}" y="{y+0.6}" width="{X1-X0:.2f}" height="{h-1.2}" fill="#ff8a1e" fill-opacity="0.16"/>')
        HX = x + 1 + 0.52 * (w - 2)
        prev.append(f'<line x1="{HX:.2f}" y1="{y+0.4}" x2="{HX:.2f}" y2="{y+h-0.4}" stroke="#ff8a1e" stroke-width="0.5"/>')
        demo = {"VARI_PARAM": 0, "SOS_PARAM": 150, "GENE_PARAM": -150, "SLIDE_PARAM": -150,
                "MORPH_PARAM": -60, "ORGANIZE_PARAM": -150, "GENE_ATT_PARAM": 0, "VARI_ATT_PARAM": 0, "SLIDE_ATT_PARAM": 0}
        bt = inner(button_svgs()[0])
        for name, (kind, jx, jy) in LAYOUT.items():
            if kind in knobs:
                fg, bg, D = knobs[kind]
                fgi = inner(fg).replace('id="g"', f'id="g_{name}"').replace("url(#g)", f"url(#g_{name})")
                prev.append(f'<g transform="translate({jx-D/2:.3f},{jy-D/2:.3f})">{inner(bg)}'
                            f'<g transform="rotate({demo.get(name,-110)} {D/2} {D/2})">{fgi}</g></g>')
            elif kind in ("in", "inBox", "out"):
                hexp = " ".join(f"{jx+4.2*math.cos(math.radians(30+60*i)):.2f},{jy+4.2*math.sin(math.radians(30+60*i)):.2f}" for i in range(6))
                prev.append(f'<polygon points="{hexp}" fill="#b9bcc0" stroke="#555" stroke-width="0.15"/>'
                            f'<circle cx="{jx}" cy="{jy}" r="2.9" fill="#8e9196"/><circle cx="{jx}" cy="{jy}" r="1.85" fill="#030405"/>')
            elif kind == "btn":
                col = {"REC_PARAM": "#ff3b30", "SPLICE_PARAM": "#ff8a1e", "SHIFT_PARAM": "#5ff2e6"}[name]
                prev.append(f'<g transform="translate({jx-BTN/2:.3f},{jy-BTN/2:.3f})">{bt.replace("url(#b)", "url(#b)")}</g>'
                            f'<rect x="{jx-2.0:.2f}" y="{jy-2.0:.2f}" width="4" height="4" rx="0.5" fill="{col}"/>')
        write(dst, svg_doc("\n".join(prev), W, H))


if __name__ == "__main__":
    main()
