#!/usr/bin/env python3
"""Letras de trazo de los paneles Metcha (las mismas que Metcha Vitra) y
utilidades de dibujo. Necesita shapely (pip install shapely)."""
import math

from shapely import affinity
from shapely.geometry import LineString, box
from shapely.geometry.polygon import orient
from shapely.ops import unary_union

WHITE, BG, DIM = "#f4f1ea", "#10141c", "#8a8278"

# ------------------------------------------------------------------ letras de trazo
G = {
 "A": (0.5, [[(0,1),(0.2,0),(0.3,0),(0.5,1)], [(0.08,0.6),(0.42,0.6)]]),
 "C": (0.48, [[(0.48,0.1),(0.38,0),(0.1,0),(0,0.14),(0,0.86),(0.1,1),(0.38,1),(0.48,0.9)]]),
 "D": (0.48, [[(0,0),(0,1),(0.28,1),(0.48,0.74),(0.48,0.26),(0.28,0),(0,0)]]),
 "E": (0.42, [[(0.42,0),(0,0),(0,1),(0.42,1)], [(0,0.5),(0.32,0.5)]]),
 "F": (0.42, [[(0.42,0),(0,0),(0,1)], [(0,0.5),(0.32,0.5)]]),
 "I": (0.06, [[(0.03,0),(0.03,1)]]),
 "K": (0.45, [[(0,0),(0,1)], [(0.45,0),(0,0.58)], [(0.13,0.43),(0.45,1)]]),
 "L": (0.4, [[(0,0),(0,1),(0.4,1)]]),
 "M": (0.56, [[(0,1),(0,0),(0.28,0.62),(0.56,0),(0.56,1)]]),
 "N": (0.46, [[(0,1),(0,0),(0.46,1),(0.46,0)]]),
 "O": (0.48, [[(0.1,0),(0.38,0),(0.48,0.13),(0.48,0.87),(0.38,1),(0.1,1),(0,0.87),(0,0.13),(0.1,0)]]),
 "P": (0.46, [[(0,1),(0,0),(0.38,0),(0.46,0.1),(0.46,0.4),(0.38,0.5),(0,0.5)]]),
 "R": (0.46, [[(0,1),(0,0),(0.38,0),(0.46,0.1),(0.46,0.4),(0.38,0.5),(0,0.5)], [(0.22,0.5),(0.46,1)]]),
 "S": (0.46, [[(0.46,0.1),(0.38,0),(0.08,0),(0,0.1),(0,0.38),(0.46,0.62),(0.46,0.9),(0.38,1),(0.08,1),(0,0.9)]]),
 "T": (0.5, [[(0,0),(0.5,0)], [(0.25,0),(0.25,1)]]),
 "U": (0.46, [[(0,0),(0,0.86),(0.1,1),(0.36,1),(0.46,0.86),(0.46,0)]]),
 "V": (0.5, [[(0,0),(0.2,1),(0.3,1),(0.5,0)]]),
 "W": (0.62, [[(0,0),(0.12,1),(0.18,1),(0.31,0.35),(0.44,1),(0.5,1),(0.62,0)]]),
 "X": (0.46, [[(0,0),(0.46,1)], [(0.46,0),(0,1)]]),
 "Y": (0.5, [[(0,0),(0.25,0.5),(0.5,0)], [(0.25,0.5),(0.25,1)]]),
 "Z": (0.46, [[(0,0),(0.46,0),(0,1),(0.46,1)]]),
 "G": (0.48, [[(0.48,0.1),(0.38,0),(0.1,0),(0,0.14),(0,0.86),(0.1,1),(0.38,1),(0.48,0.86),(0.48,0.55),(0.26,0.55)]]),
 "H": (0.46, [[(0,0),(0,1)], [(0.46,0),(0.46,1)], [(0,0.5),(0.46,0.5)]]),
 "-": (0.3, [[(0.02,0.55),(0.28,0.55)]]),
 ".": (0.08, [[(0.04,0.86),(0.04,1)]]),
 "[": (0.18, [[(0.18,0),(0,0),(0,1),(0.18,1)]]),
 "]": (0.18, [[(0,0),(0.18,0),(0.18,1),(0,1)]]),
 "/": (0.35, [[(0,1),(0.35,0)]]),
 " ": (0.3, []),
}
WF = 0.72

out = []

def text(s, x, y, size, anchor="middle", rot=0, fill=WHITE, track=0.0, weight=1.0):
    """Texto con trazos rectos y uniformes. (x, y) = línea base.

    Cada letra se convierte en contorno relleno y se recorta entre la línea base y
    la altura de mayúsculas, así todas las letras miden exactamente lo mismo y los
    extremos de las diagonales quedan planos (horizontales)."""
    h = size * 0.72
    sw = max(0.28, 0.075 * h) * weight
    hh = h - sw                       # recorrido de los centros de trazo
    gap = 0.16 * h + track
    total = sum(G[c][0] * h * WF for c in s) + gap * (len(s) - 1)
    cx = {"middle": -total / 2, "start": 0, "end": -total}[anchor]
    geoms = []
    for c in s:
        w, strokes = G[c]
        for st in strokes:
            pts = [(cx + px * WF * h, -sw / 2 - (1 - py) * hh) for px, py in st]
            # los extremos de trazos no horizontales que tocan base o techo se
            # alargan para que el recorte los deje planos
            for i, j in ((0, 1), (-1, -2)):
                if st[i][1] in (0, 1) and st[i][1] != st[j][1]:
                    dx, dy = pts[i][0] - pts[j][0], pts[i][1] - pts[j][1]
                    L = math.hypot(dx, dy)
                    pts[i] = (pts[i][0] + dx / L * sw * 3, pts[i][1] + dy / L * sw * 3)
            geoms.append(LineString(pts).buffer(sw / 2, cap_style="flat",
                                                join_style="mitre", mitre_limit=10))
        cx += w * WF * h + gap
    if not geoms:
        return
    g = unary_union(geoms).intersection(box(-1e3, -h, 1e3, 0))
    g = affinity.translate(affinity.rotate(g, rot, origin=(0, 0)), x, y)
    polys = list(g.geoms) if hasattr(g, "geoms") else [g]
    d = []
    for poly in polys:
        if poly.geom_type != "Polygon" or poly.is_empty:
            continue
        poly = orient(poly, 1.0)
        for ring in [poly.exterior, *poly.interiors]:
            c = list(ring.coords)[:-1]
            d.append("M" + " L".join(f"{p:.3f},{q:.3f}" for p, q in c) + " Z")
    out.append(f'<path fill="{fill}" fill-rule="evenodd" stroke="none" d="{" ".join(d)}"/>')

def line(pts, w=0.45, col=WHITE):
    d = "M" + " L".join(f"{a:.2f},{b:.2f}" for a, b in pts)
    out.append(f'<path d="{d}" fill="none" stroke="{col}" stroke-width="{w}" stroke-linejoin="miter"/>')

def dashed(x, y0, y1, dash=2.2, gap=1.2, w=0.45, col=WHITE):
    y = y0
    while y < y1:
        line([(x, y), (x, min(y + dash, y1))], w, col)
        y += dash + gap

def arrow(x1, y1, x2, y2, col=DIM, w=0.35):
    a = math.atan2(y2 - y1, x2 - x1); h = 1.0
    line([(x1, y1), (x2, y2)], w, col)
    for s in (1, -1):
        line([(x2, y2), (x2 - h * math.cos(a + s * 0.6), y2 - h * math.sin(a + s * 0.6))], w, col)

def text_arrows(s, x, y, size, rot, track=0.0, gap=0.6, length=1.4):
    """Flechas en los dos extremos del texto, alineadas con su eje."""
    h = size * 0.72
    total = sum(G[c][0] * h * WF for c in s) + (0.16 * h + track) * (len(s) - 1)
    ux, uy = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    cx, cy = x + uy * h / 2, y - ux * h / 2          # centro del texto (mitad de la altura)
    d0 = total / 2 + gap
    sx, sy = cx - ux * d0, cy - uy * d0
    ex, ey = cx + ux * d0, cy + uy * d0
    arrow(sx, sy, sx - ux * length, sy - uy * length)
    arrow(ex, ey, ex + ux * length, ey + uy * length)

def svg_doc(body, w, h):
    return (f'<?xml version="1.0" encoding="UTF-8"?>\n<svg xmlns="http://www.w3.org/2000/svg" '
            f'width="{w}mm" height="{h}mm" viewBox="0 0 {w} {h}">\n{body}\n</svg>\n')

# ------------------------------------------------------------------ componentes
def knob_svgs(D):
    r = D / 2
    cap = D / 2.76
    c = r
    fg = (f'<defs><radialGradient id="g" cx="0.4" cy="0.35" r="0.7"><stop offset="0" stop-color="#ffffff"/>'
          f'<stop offset="0.8" stop-color="#ece8df"/><stop offset="1" stop-color="#cfc9bd"/></radialGradient></defs>'
          f'<rect x="{c-cap*0.22:.3f}" y="{c-cap*1.32:.3f}" width="{cap*0.44:.3f}" height="{cap*1.32:.3f}" fill="{WHITE}"/>'
          f'<circle cx="{c}" cy="{c}" r="{cap:.3f}" fill="url(#g)"/>')
    bg = [f'<circle cx="{c}" cy="{c}" r="{r-0.05:.3f}" fill="#06080c" stroke="#1c222c" stroke-width="0.1"/>']
    for i in range(18):
        a = math.radians(i * 20)
        bg.append(f'<line x1="{c+math.cos(a)*cap*1.15:.3f}" y1="{c+math.sin(a)*cap*1.15:.3f}" '
                  f'x2="{c+math.cos(a)*(r-0.2):.3f}" y2="{c+math.sin(a)*(r-0.2):.3f}" stroke="#222a35" stroke-width="0.35"/>')
    return svg_doc(fg, D, D), svg_doc("".join(bg), D, D)

