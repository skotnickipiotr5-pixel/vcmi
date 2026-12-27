import colorsys, json, sys
import numpy as np, cv2
from PIL import Image, ImageDraw
sys.path.insert(0, '/home/claude/lots-port/tools')
from h3def import Def
D = Def('/tmp/toa/sprites/creatures/dungeon/battle/lvl4Alt.def')
PAL = np.array(D.palette, dtype=np.uint8)
HSV = np.array([colorsys.rgb_to_hsv(*(c / 255.0 for c in p)) for p in D.palette])
FR = {}
for g, fl in D.groups.items():
    for f in fl:
        FR.setdefault(f.name, f)

def full(f):
    px = np.zeros((f.full_h, f.full_w), np.uint8)
    if f.w:
        px[f.top:f.top + f.h, f.left:f.left + f.w] = np.frombuffer(f.pixels, np.uint8).reshape(f.h, f.w)
    return px

def bowlike(idx):
    """palette indices that look like the bow: gold/orange/brown, dark, or the pale string"""
    h, s, v = HSV[idx, 0] * 360, HSV[idx, 1], HSV[idx, 2]
    gold = (h >= 18) & (h <= 60) & (s > 0.30)
    dark = v < 0.22
    return gold | dark

def apply(name, polys=(), strings=(), keep=(), cut=(), gold=()):
    px = full(FR[name]).copy()
    H, W = px.shape
    reg = np.zeros((H, W), np.uint8)
    for p in polys:
        cv2.fillPoly(reg, [np.array(p, np.int32)], 1)
    kp = np.zeros((H, W), np.uint8)
    for p in keep:
        cv2.fillPoly(kp, [np.array(p, np.int32)], 1)
    opaque = px >= 8
    rem = (reg == 1) & opaque & bowlike(px) & (kp == 0)
    # strings: thin lines given as point lists, removed regardless of colour (brush 1px)
    sm = np.zeros((H, W), np.uint8)
    for s in strings:
        cv2.polylines(sm, [np.array(s, np.int32)], False, 1, thickness=2)
    rem |= (sm == 1) & opaque & (kp == 0)
    gm = np.zeros((H, W), np.uint8)
    for p in gold:
        cv2.fillPoly(gm, [np.array(p, np.int32)], 1)
    hh, ss, vv = HSV[px, 0] * 360, HSV[px, 1], HSV[px, 2]
    goldish = ((hh >= 22) & (hh <= 60) & (ss > 0.35)) | ((ss < 0.32) & (vv > 0.6))
    rem |= (gm == 1) & opaque & goldish
    reg |= gm
    cm = np.zeros((H, W), np.uint8)
    for p in cut:
        cv2.fillPoly(cm, [np.array(p, np.int32)], 1)
    rem |= (cm == 1) & opaque
    reg |= cm
    # whole components inside the region: small leftovers (isolated) also go
    left = opaque & ~rem
    n, lab, st, _ = cv2.connectedComponentsWithStats(left.astype(np.uint8), connectivity=8)
    big = 1 + int(np.argmax(st[1:, cv2.CC_STAT_AREA])) if n > 1 else 0
    near = cv2.dilate(reg, np.ones((7, 7), np.uint8))
    for i in range(1, n):
        if i != big and st[i, cv2.CC_STAT_AREA] < 60 and near[lab == i].any():
            rem |= lab == i
    # decide fill vs. clear: a removed pixel with mostly body around it is repainted
    body = (opaque & ~rem).astype(np.uint8)
    dens = cv2.blur(body.astype(np.float32), (5, 5))
    fill = rem & (dens > 0.55)
    clear = rem & ~fill
    rgb = PAL[px]
    out = px.copy()
    out[clear] = 0
    if fill.any():
        inp = cv2.inpaint(np.ascontiguousarray(rgb[:, :, ::-1]), fill.astype(np.uint8), 2, cv2.INPAINT_TELEA)[:, :, ::-1]
        cand = PAL[8:].astype(np.int32)
        ys, xs = np.nonzero(fill)
        cols = inp[ys, xs].astype(np.int32)
        dist = ((cols[:, None, :] - cand[None, :, :]) ** 2).sum(-1)
        out[ys, xs] = dist.argmin(1) + 8
    # shadow of removed outer pixels is left as is (it is under the body)
    return out, rem

def preview(name, out, rem, path, box=(135, 145, 290, 272), S=4):
    x0, y0, x1, y1 = box
    def img(px, mark=None):
        rgb = PAL[px].copy(); rgb[px < 8] = (70, 110, 70)
        if mark is not None: rgb[mark] = (255, 0, 255)
        return cv2.resize(rgb[y0:y1, x0:x1], None, fx=S, fy=S, interpolation=cv2.INTER_NEAREST)
    a = img(full(FR[name]), rem); b = img(out)
    Image.fromarray(np.hstack([a, np.zeros((a.shape[0], 6, 3), np.uint8), b])).save(path)

def zoom(name, box, path, S=8, out=None):
    from PIL import ImageDraw
    x0, y0, x1, y1 = box
    px = full(FR[name]) if out is None else out
    rgb = PAL[px].copy(); rgb[px < 8] = (70, 110, 70)
    im = Image.fromarray(cv2.resize(rgb[y0:y1, x0:x1], None, fx=S, fy=S, interpolation=cv2.INTER_NEAREST))
    dr = ImageDraw.Draw(im)
    for x in range(x0, x1):
        if x % 5 == 0:
            dr.line([((x - x0) * S, 0), ((x - x0) * S, im.height)], fill=(255, 255, 0) if x % 10 == 0 else (120, 120, 120))
            if x % 10 == 0: dr.text(((x - x0) * S + 2, 2), str(x), fill=(255, 255, 0))
    for y in range(y0, y1):
        if y % 5 == 0:
            dr.line([(0, (y - y0) * S), (im.width, (y - y0) * S)], fill=(255, 255, 0) if y % 10 == 0 else (120, 120, 120))
            if y % 10 == 0: dr.text((2, (y - y0) * S + 2), str(y), fill=(255, 255, 0))
    im.save(path)

def grid(names, box, path, S=6, outs=None):
    tiles = []
    for i, n in enumerate(names):
        zoom(n, box, '/tmp/_z.png', S=S, out=None if outs is None else outs[i])
        im = Image.open('/tmp/_z.png'); d = ImageDraw.Draw(im); d.text((im.width - 70, im.height - 12), n.replace('.pcx', ''), fill=(255, 80, 255))
        tiles.append(im)
    w, h = tiles[0].size
    cols = 2
    sh = Image.new('RGB', (cols * w + 4, ((len(tiles) + 1) // 2) * (h + 4)), (0, 0, 0))
    for i, t in enumerate(tiles):
        sh.paste(t, ((i % cols) * (w + 4), (i // cols) * (h + 4)))
    sh.save(path)
