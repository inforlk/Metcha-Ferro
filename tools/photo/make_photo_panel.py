#!/usr/bin/env python3
"""Panel 'foto' de Metcha Ferro: calco (traced.json) + anillos/cuadros limpios +
título FERRO con las letras de Vitra. Genera:
  out/MetchaFerroPhoto.svg        panel
  out/components/*.svg            knobs y botones redondos como los de la foto
  out/FerroPhotoLayout.hpp        posiciones + geometría de las luces
  out/preview.svg                 vista previa con componentes y luces encendidas
"""
import json, math, os, re, sys
sys.path.insert(0, '/home/user/Metcha-Ferro/tools')
import metcha_letters as ML
from positions import P, BIG, SMALL, RINGS, REEL, CVBOX, TICKS
from svgpathtools import parse_path

W, H = 101.6, 128.5
BG, WHITE, CREAM = "#1d1f23", "#e8ecee", "#f2e8bc"
OUT = "out"
os.makedirs(OUT + "/components", exist_ok=True)
T = json.load(open("traced.json"))
KD = {"big": 12.8, "small": 10.4}

def svg_doc(body, w, h):
    return (f'<?xml version="1.0" encoding="UTF-8"?>\n<svg xmlns="http://www.w3.org/2000/svg" '
            f'width="{w}mm" height="{h}mm" viewBox="0 0 {w} {h}">\n{body}\n</svg>\n')

# --------------------------------------------------------------- luces (geometría)
def flatten(d, step=0.25):
    """Trazado SVG -> lista de polígonos (cada subtrazado)."""
    polys = []
    for sub in parse_path(d).continuous_subpaths():
        pts = []
        for seg in sub:
            n = max(2, int(seg.length() / step))
            for i in range(n):
                z = seg.point(i / n)
                pts.append((round(z.real, 3), round(z.imag, 3)))
        polys.append(pts)
    return polys

# arcos de VARI-SPEED: concéntricos (medidos en la foto), simétricos respecto al knob
ARC_C = ((49.25, 43.5), (52.25, 43.5))
ARC_RADII = (8.95, 10.95, 12.1, 13.1, 14.35, 15.45)
ARC_A = (-58.0, 34.0)      # grados, lado derecho (el izquierdo es el espejo)
ARC_W = 0.5
# los arcos no pisan la serigrafía blanca: se cortan donde la tocan (con margen)
import numpy as _np
from PIL import Image as _Image
from scipy import ndimage as _nd
_wm = _np.asarray(_Image.open("dbg_white.png").convert("L")) > 128
_SC = _wm.shape[1] / W
_wm = _nd.binary_dilation(_wm, iterations=int(0.55 * _SC))
def arc_segments(side, r):
    cx, cy = ARC_C[side]
    a0, a1 = ARC_A
    segs, cur = [], None
    n = 400
    for i in range(n + 1):
        t = i / n
        a = a0 + (a1 - a0) * t
        if side == 0: a = 180 - a
        x = cx + r * math.cos(math.radians(a)); y = cy + r * math.sin(math.radians(a))
        hit = _wm[min(_wm.shape[0] - 1, int(y * _SC)), min(_wm.shape[1] - 1, int(x * _SC))]
        if not hit:
            if cur is None: cur = [t, t]
            cur[1] = t
        elif cur is not None:
            segs.append(cur); cur = None
    if cur is not None: segs.append(cur)
    return [sg for sg in segs if (sg[1] - sg[0]) * (a1 - a0) * math.pi / 180 * r > 0.8]
def seg_d(side, r, t0, t1):
    cx, cy = ARC_C[side]
    a0 = ARC_A[0] + (ARC_A[1] - ARC_A[0]) * t0
    a1 = ARC_A[0] + (ARC_A[1] - ARC_A[0]) * t1
    if side == 0: a0, a1 = 180 - a1, 180 - a0
    p0 = (cx + r * math.cos(math.radians(a0)), cy + r * math.sin(math.radians(a0)))
    p1 = (cx + r * math.cos(math.radians(a1)), cy + r * math.sin(math.radians(a1)))
    return f"M{p0[0]:.3f},{p0[1]:.3f} A{r},{r} 0 0 1 {p1[0]:.3f},{p1[1]:.3f}"
def arc_d(side, r):
    cx, cy = ARC_C[side]
    a0, a1 = ARC_A
    if side == 0: a0, a1 = 180 - a1, 180 - a0
    p0 = (cx + r * math.cos(math.radians(a0)), cy + r * math.sin(math.radians(a0)))
    p1 = (cx + r * math.cos(math.radians(a1)), cy + r * math.sin(math.radians(a1)))
    return f"M{p0[0]:.3f},{p0[1]:.3f} A{r},{r} 0 0 1 {p1[0]:.3f},{p1[1]:.3f}"
def arcs_lit(side, col):
    """Encendidos: se desvanecen hacia arriba como en la foto."""
    o = []
    cx, cy = ARC_C[side]
    n = 24
    for r in ARC_RADII:
        for i in range(n):
            t0, t1 = i / n, (i + 1) / n
            segs_ = arc_segments(side, r)
            ok_ = [(max(t0, g0), min(t1, g1)) for g0, g1 in segs_ if min(t1, g1) > max(t0, g0)]
            if not ok_: continue
            t0, t1 = ok_[0]
            a0 = ARC_A[0] + (ARC_A[1] - ARC_A[0]) * t0
            a1 = ARC_A[0] + (ARC_A[1] - ARC_A[0]) * t1 + (0.3 if t1 == (i + 1) / n else 0.0)
            if side == 0: a0, a1 = 180 - a1, 180 - a0
            p0 = (cx + r * math.cos(math.radians(a0)), cy + r * math.sin(math.radians(a0)))
            p1 = (cx + r * math.cos(math.radians(a1)), cy + r * math.sin(math.radians(a1)))
            op = 0.12 + 0.85 * min(1.0, (t0 + 0.05) * 1.6)
            o.append(f'<path d="M{p0[0]:.3f},{p0[1]:.3f} A{r},{r} 0 0 1 {p1[0]:.3f},{p1[1]:.3f}" fill="none" stroke="{col}" stroke-opacity="{op:.2f}" stroke-width="{ARC_W}"/>')
    return "".join(o)
def arcs_svg(side, col, op=1.0):
    return "".join(f'<path d="{seg_d(side, r, t0, t1)}" fill="none" stroke="{col}" stroke-opacity="{op}" stroke-width="{ARC_W}" stroke-linecap="round"/>'
                   for r in ARC_RADII for t0, t1 in arc_segments(side, r))
bars = T["bars"]
# barras centradas entre los corchetes (x 0.75..14.45, y 99.45..107.6)
_bw, _bc = 11.2, (0.75 + 14.45) / 2
bars["x0"], bars["x1"] = round(_bc - _bw / 2, 2), round(_bc + _bw / 2, 2)
_rows = bars["rows"]; _h = _rows[-1][1] - _rows[0][0]; _off = (99.45 + 107.6) / 2 - (_rows[0][0] + _h / 2)
bars["rows"] = [(round(a + _off, 2), round(b + _off, 2)) for a, b in _rows]
SPLICE_WIN = (62.75, 98.25, 71.45, 103.5)    # centrada en el marco (interior 61.93-72.28 x 97.44-104.31)    # ventana SPLICE (interior)
REEL_R = 4.35

def poly_path(polys):
    return " ".join("M" + " L".join(f"{x:.3f},{y:.3f}" for x, y in p) + " Z" for p in polys)

# --------------------------------------------------------------- panel
def panel(lit=False):
    o = [f'<rect width="{W}" height="{H}" fill="{BG}"/>']
    o.append(f'<path fill="{WHITE}" fill-rule="evenodd" d="{" ".join(T["white"])}"/>')
    o.append(f'<path fill="{CREAM}" fill-rule="evenodd" d="{" ".join(T["yellow"])}"/>')
    for k, rs in RINGS.items():
        x, y = P[k]
        for r in rs:
            o.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="none" stroke="{WHITE}" stroke-width="0.45"/>')
    # REC: unión del aro doble con la barra de la derecha
    _x, _y = P["REC_INPUT"]
    o.append(f'<line x1="{_x + 5.5:.2f}" y1="{_y}" x2="27.7" y2="{_y}" stroke="{WHITE}" stroke-width="0.45"/>')
    for x, y0, y1 in TICKS:
        o.append(f'<line x1="{x}" y1="{y0:.2f}" x2="{x}" y2="{y1:.2f}" stroke="{WHITE}" stroke-width="0.58"/>')
    for x0, y0, x1, y1 in CVBOX.values():
        o.append(f'<rect x="{x0}" y="{y0}" width="{x1-x0:.2f}" height="{y1-y0:.2f}" fill="{WHITE}"/>')
    # luces apagadas (impresión translúcida)
    o.append(arcs_svg(0, "#3b2e26"))
    o.append(arcs_svg(1, "#25332a"))
    # corchetes de las barras de CV OUT
    for pts in (((1.5, 99.45), (0.75, 99.45), (0.75, 107.6), (1.5, 107.6)), ((13.7, 99.45), (14.45, 99.45), (14.45, 107.6), (13.7, 107.6))):
        o.append('<polyline points="' + " ".join(f"{a},{b}" for a, b in pts) + f'" fill="none" stroke="{WHITE}" stroke-width="0.45"/>')
    for y0, y1 in bars["rows"]:
        o.append(f'<rect x="{bars["x0"]}" y="{y0}" width="{bars["x1"]-bars["x0"]:.2f}" height="{y1-y0:.2f}" rx="0.45" fill="#3a2424"/>')
    x, y, r = REEL
    o.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="#11151c" stroke="{WHITE}" stroke-width="0.45"/>')
    o.append(f'<rect x="{SPLICE_WIN[0]}" y="{SPLICE_WIN[1]}" width="{SPLICE_WIN[2]-SPLICE_WIN[0]:.2f}" height="{SPLICE_WIN[3]-SPLICE_WIN[1]:.2f}" fill="#16211d"/>')
    # ranura (decorativa)
    o.append(f'<rect x="84.3" y="114.6" width="15.6" height="5.4" rx="0.4" fill="#16181b" stroke="#8d9296" stroke-width="0.35"/>')
    o.append(f'<rect x="86.0" y="116.6" width="11.6" height="1.5" fill="#050506"/>')
    # título
    ML.out.clear()
    ML.text("FERRO", W / 2, 7.6, 6.0, track=0.95, weight=1.4, fill=WHITE)
    o += ML.out
    return o

# --------------------------------------------------------------- componentes
def knob_svgs(D):
    r = D / 2; c = r; cap = r * (4.6 / 6.4)
    bg = [f'<circle cx="{c}" cy="{c}" r="{r-0.05:.3f}" fill="#0d0d0e"/>']
    for i in range(30):
        a = math.radians(i * 12)
        bg.append(f'<line x1="{c+math.cos(a)*(cap+0.4):.3f}" y1="{c+math.sin(a)*(cap+0.4):.3f}" x2="{c+math.cos(a)*(r-0.15):.3f}" '
                  f'y2="{c+math.sin(a)*(r-0.15):.3f}" stroke="#202124" stroke-width="0.35"/>')
    fg = (f'<defs><radialGradient id="g" cx="0.42" cy="0.38" r="0.7"><stop offset="0" stop-color="#f6f6f4"/>'
          f'<stop offset="0.85" stop-color="#e6e6e2"/><stop offset="1" stop-color="#c9c9c4"/></radialGradient></defs>'
          f'<rect x="{c-0.75:.3f}" y="{0.2:.3f}" width="1.5" height="{c-0.2:.3f}" rx="0.25" fill="#d6d6d2"/>'
          f'<circle cx="{c}" cy="{c}" r="{cap:.3f}" fill="url(#g)"/>')
    return svg_doc(fg, D, D), svg_doc("".join(bg), D, D)

def button_svgs(kind):
    if kind == "led":   # REC / SPLICE: botón con LED en bisel gris
        D = 5.9; c = D / 2
        f = []
        for top in ("#a9a9a6", "#8d8d8a"):
            f.append(svg_doc(f'<circle cx="{c}" cy="{c}" r="{c-0.05}" fill="#6a6a68"/>'
                             f'<circle cx="{c}" cy="{c}" r="{c-0.45}" fill="{top}"/>'
                             f'<circle cx="{c}" cy="{c}" r="{c-1.0}" fill="#4a4a3c"/>', D, D))
        return f
    D = 6.2; c = D / 2   # SHIFT: botón blanco
    return [svg_doc(f'<circle cx="{c}" cy="{c}" r="{c-0.05}" fill="#1a1a1c"/><circle cx="{c}" cy="{c}" r="{c-0.7}" fill="{t}"/>', D, D)
            for t in ("#d9dbe0", "#b9bbc0")]

def write(path, s):
    open(path, "w").write(s); print("escrito", path)

def main():
    body = "\n".join(panel())
    write(f"{OUT}/MetchaFerroPhoto.svg", svg_doc(body, W, H))
    kn = {}
    for kind, D in KD.items():
        fg, bg = knob_svgs(D)
        name = "FerroPhotoKnob" + ("Big" if kind == "big" else "Small")
        write(f"{OUT}/components/{name}.svg", fg); write(f"{OUT}/components/{name}_bg.svg", bg)
        kn[kind] = (fg, bg, D)
    led = button_svgs("led"); wb = button_svgs("white")
    for i in range(2):
        write(f"{OUT}/components/FerroPhotoLedButton_{i}.svg", led[i])
        write(f"{OUT}/components/FerroPhotoShiftButton_{i}.svg", wb[i])

    # cabecera C++
    h = ["// Generado por tools/make_photo_panel.py: no editar a mano.", "#pragma once", "#include <rack.hpp>", "",
         "namespace ferro_photo {", ""]
    for k, (x, y) in P.items():
        h.append(f"static const rack::math::Vec {k} = rack::mm2px(rack::math::Vec({x:.3f}f, {y:.3f}f));")
    h.append(f"static const rack::math::Vec REEL_LIGHT = rack::mm2px(rack::math::Vec({REEL[0]}f, {REEL[1]}f));")
    h.append(f"static const float REEL_R = {REEL_R}f;")
    h.append(f"static const float SPLICE_WIN[4] = {{{', '.join(f'{v}f' for v in SPLICE_WIN)}}};")
    h.append(f"static const float BARS_X[2] = {{{bars['x0']}f, {bars['x1']}f}};")
    h.append(f"static const float BARS_Y[{2*len(bars['rows'])}] = {{{', '.join(f'{v}f' for r in bars['rows'] for v in r)}}};")
    h.append(f"static const float ARC_C[4] = {{{ARC_C[0][0]}f, {ARC_C[0][1]}f, {ARC_C[1][0]}f, {ARC_C[1][1]}f}};")
    h.append(f"static const float ARC_RADII[{len(ARC_RADII)}] = {{{', '.join(f'{r}f' for r in ARC_RADII)}}};")
    h.append(f"static const float ARC_A[2] = {{{ARC_A[0]}f, {ARC_A[1]}f}};")
    segs = [(sd, r, t0, t1) for sd in (0, 1) for r in ARC_RADII for t0, t1 in arc_segments(sd, r)]
    h.append(f"// tramos de arco: lado (0 = izq), radio, t0, t1 (0 = arriba, 1 = abajo)")
    h.append(f"static const float ARC_SEGS[{4*len(segs)}] = {{{', '.join(f'{v:.4f}f' for sg in segs for v in sg)}}};")
    h.append(f"static const int ARC_SEGS_N = {len(segs)};")
    h.append(f"static const float ARC_W = {ARC_W}f;")
    h += ["", "} // namespace ferro_photo", ""]
    write(f"{OUT}/FerroPhotoLayout.hpp", "\n".join(h))

    # vista previa con luces encendidas como en la foto
    inner = lambda d: re.sub(r'^.*?<svg[^>]*>|</svg>\s*$', "", d, flags=re.S)
    pv = [body]
    pv.append(arcs_lit(0, "#ff8a30"))
    pv.append(arcs_lit(1, "#3ee86a"))
    for i, (y0, y1) in enumerate(bars["rows"]):
        pv.append(f'<rect x="{bars["x0"]}" y="{y0}" width="{bars["x1"]-bars["x0"]:.2f}" height="{y1-y0:.2f}" rx="0.45" fill="#ff4030" fill-opacity="{0.9 - 0.12*i:.2f}"/>')
    pv.append(f'<circle cx="{REEL[0]}" cy="{REEL[1]}" r="{REEL_R}" fill="#3d7bff"/>')
    pv.append(f'<rect x="{SPLICE_WIN[0]}" y="{SPLICE_WIN[1]}" width="{SPLICE_WIN[2]-SPLICE_WIN[0]:.2f}" height="{SPLICE_WIN[3]-SPLICE_WIN[1]:.2f}" fill="#25d9a0"/>')
    ang = {"VARI_PARAM": 70, "GENE_PARAM": -140, "SLIDE_PARAM": -140, "MORPH_PARAM": -110, "ORGANIZE_PARAM": -140,
           "SOS_PARAM": 0, "GENE_ATT_PARAM": 0, "SLIDE_ATT_PARAM": 0, "VARI_ATT_PARAM": 0}
    for k, (x, y) in P.items():
        if k in BIG or k in SMALL:
            fg, bg, D = kn["big" if k in BIG else "small"]
            fgi = inner(fg).replace('id="g"', f'id="g{k}"').replace("url(#g)", f"url(#g{k})")
            pv.append(f'<g transform="translate({x-D/2:.3f},{y-D/2:.3f})">{inner(bg)}<g transform="rotate({ang[k]} {D/2} {D/2})">{fgi}</g></g>')
        elif k.endswith(("INPUT", "OUTPUT")):
            hexp = " ".join(f"{x+3.9*math.cos(math.radians(30+60*i)):.2f},{y+3.9*math.sin(math.radians(30+60*i)):.2f}" for i in range(6))
            pv.append(f'<polygon points="{hexp}" fill="#b9bcc0" stroke="#555" stroke-width="0.15"/>'
                      f'<circle cx="{x}" cy="{y}" r="2.9" fill="#8e9196"/><circle cx="{x}" cy="{y}" r="1.85" fill="#030405"/>')
        elif k in ("REC_PARAM", "SPLICE_PARAM"):
            D = 5.9
            pv.append(f'<g transform="translate({x-D/2:.3f},{y-D/2:.3f})">{inner(led[0])}</g>'
                      f'<circle cx="{x}" cy="{y}" r="1.9" fill="#e8e070"/>')
        elif k == "SHIFT_PARAM":
            D = 6.2
            pv.append(f'<g transform="translate({x-D/2:.3f},{y-D/2:.3f})">{inner(wb[0])}</g>'
                      f'<circle cx="{x}" cy="{y}" r="2.3" fill="#ffffff"/>')
    write(f"{OUT}/preview.svg", svg_doc("\n".join(pv), W, H))

    # variantes con las luces como en el original (vídeo): estado -> svg
    base = [pv[0]] + pv[5 + len(bars["rows"]):]
    def lerp(c0, c1, t):
        return "#%02x%02x%02x" % tuple(int(round(c0[i] + (c1[i] - c0[i]) * t)) for i in range(3))
    def cvcol(x):
        lo, mid, hi = (0xb0, 0x18, 0x10), (0xff, 0x60, 0x18), (0xff, 0xc8, 0x50)
        return lerp(lo, mid, x / 0.5) if x < 0.5 else lerp(mid, hi, (x - 0.5) / 0.5)
    STATES = {
        "a": dict(arcR="#30ff50", arcL="#ff2a20", cv=0.25, reel="#30e070", splice="#f29cff", btn=False),
        "b": dict(arcR="#30ff50", arcL="#ffa818", cv=0.6, reel="#30e070", splice="#6ce4ff", btn=True),
        "c": dict(arcR="#ff9a60", arcL="#b040ff", cv=0.95, reel="#30e070", splice="#50ff8c", btn=False),
        "d": dict(arcR="#30ff50", arcL="#5080ff", cv=0.0, reel="#30e070", splice="#ffd840", btn=True),
    }
    for name, st in STATES.items():
        v = list(base)
        v.append(arcs_svg(0, st["arcL"], 0.95))
        v.append(arcs_svg(1, st["arcR"], 0.95))
        if st["cv"] > 0.01:
            op = min(1.0, 0.25 + 0.75 * st["cv"])
            for y0, y1 in bars["rows"]:
                v.append(f'<rect x="{bars["x0"]}" y="{y0}" width="{bars["x1"]-bars["x0"]:.2f}" height="{y1-y0:.2f}" rx="0.45" fill="{cvcol(st["cv"])}" fill-opacity="{op:.2f}"/>')
        v.append(f'<circle cx="{REEL[0]}" cy="{REEL[1]}" r="{REEL_R}" fill="{st["reel"]}"/>')
        v.append(f'<rect x="{SPLICE_WIN[0]}" y="{SPLICE_WIN[1]}" width="{SPLICE_WIN[2]-SPLICE_WIN[0]:.2f}" height="{SPLICE_WIN[3]-SPLICE_WIN[1]:.2f}" fill="{st["splice"]}"/>')
        x, y = P["SPLICE_PARAM"]
        v.append(f'<circle cx="{x}" cy="{y}" r="1.9" fill="{"#ffffff" if st["btn"] else "#4a4a3c"}"/>')
        x, y = P["REC_PARAM"]
        v.append(f'<circle cx="{x}" cy="{y}" r="1.9" fill="#4a4a3c"/>')
        write(f"{OUT}/luces-{name}.svg", svg_doc("\n".join(v), W, H))

main()
