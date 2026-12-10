#!/usr/bin/env python3
"""Calca la foto del panel (blanco + amarillo) a trazados SVG en mm, quitando
componentes, tornillos, logotipos y zonas iluminadas (que se dibujan aparte)."""
import math, sys, json
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage
import potrace
from positions import P, BIG, SMALL, RINGS, REEL, CVBOX, TICK_ERASE

SRC = 'photo.png'
W, H = 101.6, 128.5
UP = 3
im0 = Image.open(SRC).convert('RGB')
im = im0.resize((im0.width * UP, im0.height * UP), Image.LANCZOS).filter(ImageFilter.GaussianBlur(1.2))
a = np.asarray(im).astype(np.int16)
R, G, B = a[..., 0], a[..., 1], a[..., 2]
lum = (R * 3 + G * 6 + B) / 10
sat = a.max(-1) - a.min(-1)
sx = im.width / W; sy = im.height / H
yy, xx = np.mgrid[0:im.height, 0:im.width]
X = xx / sx; Y = yy / sy
def box(x0, y0, x1, y1): return (X >= x0) & (X <= x1) & (Y >= y0) & (Y <= y1)

white = (lum > 110) & (sat < 60)
yellow = (R > 150) & (G > 120) & (B < 120) & (R - B > 60)

mask = Image.new('L', im.size, 0); d = ImageDraw.Draw(mask)
def circ(x, y, r): d.ellipse([(x - r) * sx, (y - r) * sy, (x + r) * sx, (y + r) * sy], fill=255)
def rect(x0, y0, x1, y1): d.rectangle([x0 * sx, y0 * sy, x1 * sx, y1 * sy], fill=255)
COMP = []   # (x, y, radio fijo, radio "todo dentro")
for k, (x, y) in P.items():
    if k.endswith(('_INPUT', '_OUTPUT')): COMP.append((x, y, 4.9, 5.3))
    elif k in BIG: COMP.append((x, y, 6.1, 7.4))
    elif k in SMALL: COMP.append((x, y, 5.0, 6.2))
COMP.append((*P["SPLICE_PARAM"], 2.95, 3.3))
COMP.append((*P["SHIFT_PARAM"], 3.0, 3.4))
for x_, y_, r_, _ in COMP: circ(x_, y_, r_)
for x_ in (7.26, W - 7.26):
    for y_ in (2.75, H - 2.75): circ(x_, y_, 2.9)
rect(41.0, 0.0, 62.0, 10.2)      # logotipo superior (se pone FERRO)
rect(43.0, 121.6, 59.5, H)       # logotipo inferior
rect(83.0, 112.0, 101.0, 121.5)  # ranura SD (se redibuja)
m = np.asarray(mask) > 0

# zonas iluminadas: se dibujan como luces
sat_ = sat > 45
arcL = sat_ & (R > G + 15) & box(30.0, 30.0, 45.0, 53.0)
arcR = sat_ & (G > R + 15) & box(56.0, 30.0, 70.0, 53.0)
bars = sat_ & (R > G + 25) & box(1.5, 99.0, 15.0, 108.0)
white &= ~(ndimage.binary_dilation(arcL | arcR, iterations=2))
reel = (B > R + 40) & box(30.0, 95.0, 40.0, 105.0)
splw = (G > R + 30) & box(62.5, 96.0, 73.0, 104.0)
white &= ~ndimage.binary_dilation(bars | reel | splw, iterations=4)
white &= ~box(2.4, 99.8, 14.3, 107.4)

def clean(bm):
    bm = bm & ~m
    lab, n = ndimage.label(bm)
    keep = np.ones(n + 1, bool); keep[0] = False
    for i, sl in enumerate(ndimage.find_objects(lab), 1):
        ys, xs = np.nonzero(lab[sl] == i)
        ys = (ys + sl[0].start) / sy; xs = (xs + sl[1].start) / sx
        hh = ys.max() - ys.min(); ww = xs.max() - xs.min()
        if max(hh, ww) < 0.45 or len(xs) < 0.06 * sx * sy: keep[i] = False; continue
        mx, my = xs.mean(), ys.mean()
        if max(hh, ww) < 0.8: keep[i] = False; continue
        if max(hh, ww) < 2.5 and any((mx - cx) ** 2 + (my - cy) ** 2 < (rr + 2.5) ** 2 for cx, cy, r0, rr in COMP if r0 > 4.9):
            keep[i] = False; continue
        for cx, cy, _, rr in COMP:
            if np.all((xs - cx) ** 2 + (ys - cy) ** 2 < rr * rr): keep[i] = False; break
    return keep[lab]
yellow = white & (box(28.5, 105.0, 42.0, 110.0) | box(0.0, 108.0, 3.2, 121.0))   # REC y PLAY (crema)
# anillos, aro de REEL y cuadros de CV: se borran y se redibujan limpios
for k, rs in RINGS.items():
    x_, y_ = P[k]; white &= ~(np.hypot(X - x_, Y - y_) < max(rs) + 0.3)
white &= ~(np.hypot(X - REEL[0], Y - REEL[1]) < REEL[2] + 0.35)
for b in CVBOX.values(): white &= ~box(b[0] - 0.25, b[1] - 0.25, b[2] + 0.25, b[3] + 0.25)
white |= np.hypot(X - P["REC_PARAM"][0], Y - P["REC_PARAM"][1]) < 3.4      # fondo blanco bajo el botón REC
white &= ~box(0.0, 99.0, 15.0, 108.2)
for b in TICK_ERASE: white &= ~box(*b)
white = clean(white); yellow = clean(yellow)
lab_, n_ = ndimage.label(yellow)
for i, sl in enumerate(ndimage.find_objects(lab_), 1):
    if max((sl[0].stop - sl[0].start) / sy, (sl[1].stop - sl[1].start) / sx) > 3.2: yellow[sl][lab_[sl] == i] = False
white &= ~yellow

def trace(bm, col, minarea=0.05):
    bmp = potrace.Bitmap(~bm)
    pl = bmp.trace(turdsize=int(minarea * sx * sy), alphamax=0.9, opttolerance=0.3)
    ds = []
    for c in pl:
        s = c.start_point; seg = [f"M{s.x/sx:.3f},{s.y/sy:.3f}"]
        for t in c.segments:
            if t.is_corner:
                seg.append(f"L{t.c.x/sx:.3f},{t.c.y/sy:.3f} L{t.end_point.x/sx:.3f},{t.end_point.y/sy:.3f}")
            else:
                seg.append(f"C{t.c1.x/sx:.3f},{t.c1.y/sy:.3f} {t.c2.x/sx:.3f},{t.c2.y/sy:.3f} {t.end_point.x/sx:.3f},{t.end_point.y/sy:.3f}")
        ds.append(" ".join(seg) + "Z")
    return ds

# luces: arcos de VARI-SPEED como trazados (también los usa el widget de luz)
def lightpaths(bm):
    bm = ndimage.binary_opening(bm, iterations=1)
    lab, n = ndimage.label(bm)
    sizes = ndimage.sum(np.ones_like(lab), lab, np.arange(1, n + 1))
    keepl = np.zeros(n + 1, bool); keepl[1:] = sizes > 0.3 * sx * sy
    return trace(keepl[lab], None, 0.3)
out = {
    "white": trace(white, None),
    "yellow": trace(yellow, None),
    "arcL": lightpaths(arcL),
    "arcR": lightpaths(arcR),
}
# rayas de CV OUT: filas con muchos píxeles rojos
rows = bars.sum(1) > 0.3 * (14.0 * sx) * 0.5
ys = np.nonzero(rows)[0]
stripes = []
start = ys[0]; prev = ys[0]
for y_ in list(ys[1:]) + [10 ** 9]:
    if y_ != prev + 1:
        if (prev - start) / sy > 0.3: stripes.append((round(start / sy, 2), round((prev + 1) / sy, 2)))
        start = y_
    prev = y_
xsb = np.nonzero(bars.any(0))[0]
out["bars"] = {"x0": round(xsb.min() / sx, 2), "x1": round(xsb.max() / sx, 2), "rows": stripes}
json.dump(out, open('traced.json', 'w'))
Image.fromarray((white * 255).astype(np.uint8)).resize((1050, 1328)).save('dbg_white.png')
print("blanco", len(out["white"]), "amarillo", len(out["yellow"]), "arcos", len(out["arcL"]), len(out["arcR"]), "rayas", stripes)
