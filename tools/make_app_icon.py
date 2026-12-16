#!/usr/bin/env python3
"""Render the HCorsixTH layered app icon from the upstream CorsixTH logo.

Source: CorsixTH-0.70.3/CorsixTH/Original_Logo.svg (Pawn layer, the green cross
        emblem with black outline, gradient and eye).
Plate:  dark slate plate with a soft green bloom, matching the HOpenRA
        background language (vertical gradient, corner vignette, bloom, grain).
Output: AppScope + entry background.png / foreground.png, entry startIcon.png
        (144px rounded composite, radius 35) and store/icon_1024.png.

The mark is rasterised from the SVG paths by the small software renderer below
(2x supersampled), cropped to its alpha bounds, scaled to 881px tall and gamma
lifted slightly so the dark green reads well on the dark plate.

Requires: pillow, numpy, opencv-python, shapely.
Run from the project root: python3 tools/make_app_icon.py
"""
import math
import os
import re
import xml.etree.ElementTree as ET

import cv2
import numpy as np
from PIL import Image, ImageDraw
from shapely.geometry import LineString, MultiPolygon, Polygon

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'CorsixTH-0.70.3/CorsixTH/Original_Logo.svg')
OUT = 1024
MARK_H = 881
RAD = 35
LIFT = 0.78


# --------------------------------------------------------------------------
# Minimal SVG renderer (paths + gradients + strokes), enough for Original_Logo
# --------------------------------------------------------------------------
SVG_NS = '{http://www.w3.org/2000/svg}'
XLINK = '{http://www.w3.org/1999/xlink}href'


def parse_transform(s):
    m = np.eye(3)
    if not s:
        return m
    for name, args in re.findall(r'(\w+)\(([^)]*)\)', s):
        vals = [float(v) for v in re.split(r'[,\s]+', args.strip()) if v]
        t = np.eye(3)
        if name == 'matrix':
            a, b, c, d, e, f = vals
            t = np.array([[a, c, e], [b, d, f], [0, 0, 1]], float)
        elif name == 'translate':
            tx = vals[0]
            ty = vals[1] if len(vals) > 1 else 0.0
            t = np.array([[1, 0, tx], [0, 1, ty], [0, 0, 1]], float)
        elif name == 'scale':
            sx = vals[0]
            sy = vals[1] if len(vals) > 1 else sx
            t = np.array([[sx, 0, 0], [0, sy, 0], [0, 0, 1]], float)
        elif name == 'rotate':
            a = math.radians(vals[0])
            c, s2 = math.cos(a), math.sin(a)
            t = np.array([[c, -s2, 0], [s2, c, 0], [0, 0, 1]], float)
        else:
            raise ValueError('transform not supported: ' + name)
        m = m @ t
    return m


TOKEN = re.compile(r'[MmLlCcZzHhVvSsQqTtAa]|[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?')


def parse_path(d):
    toks = TOKEN.findall(d)
    i = 0
    subpaths = []
    cur = None
    start = None
    pts = []
    cmd = None

    def flush(closed=False):
        nonlocal pts, cur, start
        if pts:
            if closed and start is not None and (pts[-1][0] != start[0] or pts[-1][1] != start[1]):
                pts.append(start)
            subpaths.append((np.array(pts, float), closed))
            pts = []

    while i < len(toks):
        t = toks[i]
        if t.isalpha():
            cmd = t
            i += 1
            if cmd in 'Zz':
                if cur is not None:
                    flush(True)
                cur = start
                continue
            if cmd in 'Mm':
                if pts:
                    flush(False)
                x = float(toks[i])
                y = float(toks[i + 1])
                i += 2
                if cmd == 'm':
                    x += (cur[0] if cur else 0.0)
                    y += (cur[1] if cur else 0.0)
                cur = (x, y)
                start = cur
                pts = [cur]
                cmd = 'l' if cmd == 'm' else 'L'
                continue
        if cmd in 'Ll':
            x = float(toks[i])
            y = float(toks[i + 1])
            i += 2
            if cmd == 'l':
                x += cur[0]
                y += cur[1]
            cur = (x, y)
            pts.append(cur)
        elif cmd in 'Hh':
            x = float(toks[i])
            i += 1
            if cmd == 'h':
                x += cur[0]
            cur = (x, cur[1])
            pts.append(cur)
        elif cmd in 'Vv':
            y = float(toks[i])
            i += 1
            if cmd == 'v':
                y += cur[1]
            cur = (cur[0], y)
            pts.append(cur)
        elif cmd in 'Cc':
            x1 = float(toks[i])
            y1 = float(toks[i + 1])
            x2 = float(toks[i + 2])
            y2 = float(toks[i + 3])
            x = float(toks[i + 4])
            y = float(toks[i + 5])
            i += 6
            if cmd == 'c':
                x1 += cur[0]
                y1 += cur[1]
                x2 += cur[0]
                y2 += cur[1]
                x += cur[0]
                y += cur[1]
            p0 = np.array(cur, float)
            p1 = np.array([x1, y1])
            p2 = np.array([x2, y2])
            p3 = np.array([x, y])
            length = np.linalg.norm(p1 - p0) + np.linalg.norm(p2 - p1) + np.linalg.norm(p3 - p2)
            n = max(8, min(96, int(length / 1.2) + 4))
            for k in range(1, n + 1):
                tval = k / float(n)
                mt = 1 - tval
                pt = mt**3 * p0 + 3 * mt**2 * tval * p1 + 3 * mt * tval**2 * p2 + tval**3 * p3
                pts.append((float(pt[0]), float(pt[1])))
            cur = (x, y)
        else:
            raise ValueError('unsupported command: ' + cmd)
    if pts:
        flush(False)
    return subpaths


def parse_style(s):
    out = {}
    if not s:
        return out
    for decl in s.split(';'):
        if ':' in decl:
            k, v = decl.split(':', 1)
            out[k.strip()] = v.strip()
    return out


def parse_color(c):
    c = c.strip()
    if c.startswith('#'):
        c = c[1:]
        if len(c) == 3:
            c = ''.join(ch * 2 for ch in c)
        return (int(c[0:2], 16) / 255.0, int(c[2:4], 16) / 255.0, int(c[4:6], 16) / 255.0)
    if c == 'black':
        return (0.0, 0.0, 0.0)
    if c == 'white':
        return (1.0, 1.0, 1.0)
    raise ValueError('color ' + c)


class SvgDoc:
    def __init__(self, path):
        self.tree = ET.parse(path)
        self.root = self.tree.getroot()
        self.W = float(self.root.attrib['width'])
        self.H = float(self.root.attrib['height'])
        self.grads = {}
        for g in self.root.iter():
            tag = g.tag.replace(SVG_NS, '')
            if tag in ('linearGradient', 'radialGradient'):
                self.grads[g.attrib['id']] = (tag, g)

    def grad_info(self, gid):
        tag, g = self.grads[gid]
        stops = []
        units = g.attrib.get('gradientUnits', 'objectBoundingBox')
        gt = parse_transform(g.attrib.get('gradientTransform'))
        attrs = dict(g.attrib)
        cur = g
        while not len(list(cur)):
            ref = cur.attrib.get(XLINK) or cur.attrib.get('href')
            if not ref:
                break
            cur = self.grads[ref[1:]][1]
        for st in cur:
            if st.tag.replace(SVG_NS, '') != 'stop':
                continue
            sty = parse_style(st.attrib.get('style', ''))
            off = st.attrib.get('offset', '0')
            off = float(off[:-1]) / 100.0 if off.endswith('%') else float(off)
            col = sty.get('stop-color', st.attrib.get('stop-color', '#000000'))
            op = float(sty.get('stop-opacity', st.attrib.get('stop-opacity', '1')))
            stops.append((off, parse_color(col), op))
        stops.sort(key=lambda s: s[0])
        return {'tag': tag, 'units': units, 'gt': gt, 'stops': stops, 'a': attrs}


def eval_gradient(info, px, py):
    # gradientTransform maps gradient space to user space, so invert first
    gt = np.linalg.inv(info['gt'])
    gx = gt[0, 0] * px + gt[0, 1] * py + gt[0, 2]
    gy = gt[1, 0] * px + gt[1, 1] * py + gt[1, 2]
    a = info['a']
    if info['tag'] == 'linearGradient':
        x1 = float(a.get('x1', 0))
        y1 = float(a.get('y1', 0))
        x2 = float(a.get('x2', 1))
        y2 = float(a.get('y2', 0))
        vx, vy = x2 - x1, y2 - y1
        d2 = vx * vx + vy * vy
        if d2 == 0:
            t = np.zeros_like(gx)
        else:
            t = ((gx - x1) * vx + (gy - y1) * vy) / d2
    else:
        cx = float(a.get('cx', 0.5))
        cy = float(a.get('cy', 0.5))
        r = float(a.get('r', 0.5))
        t = np.sqrt((gx - cx) ** 2 + (gy - cy) ** 2) / r
    t = np.clip(t, 0.0, 1.0)
    stops = info['stops']
    offs = np.array([s[0] for s in stops])
    cols = np.array([s[1] for s in stops])
    ops = np.array([s[2] for s in stops])
    r = np.interp(t, offs, cols[:, 0])
    g = np.interp(t, offs, cols[:, 1])
    b = np.interp(t, offs, cols[:, 2])
    o = np.interp(t, offs, ops)
    return np.stack([r, g, b, o], axis=-1)


class Canvas:
    def __init__(self, W, H, scale):
        self.W = int(round(W * scale))
        self.H = int(round(H * scale))
        self.scale = scale
        self.buf = np.zeros((self.H, self.W, 4), np.float32)  # premultiplied RGBA

    def paint_rgba(self, mask, color_rgba):
        ys, xs = np.where(mask > 0)
        if len(ys) == 0:
            return
        y0, y1 = ys.min(), ys.max() + 1
        x0, x1 = xs.min(), xs.max() + 1
        m = mask[y0:y1, x0:x1].astype(np.float32)
        if isinstance(color_rgba, tuple):
            col = np.empty((y1 - y0, x1 - x0, 4), np.float32)
            col[:, :, :] = color_rgba
        else:
            col = color_rgba[y0:y1, x0:x1]
        src_a = m * col[:, :, 3]
        dst = self.buf[y0:y1, x0:x1]
        dst_p = dst[:, :, :3]
        dst_a = dst[:, :, 3]
        out_a = src_a + dst_a * (1 - src_a)
        out_p = col[:, :, :3] * src_a[:, :, None] + dst_p * (1 - src_a[:, :, None])
        dst[:, :, :3] = out_p
        dst[:, :, 3] = out_a

    def to_rgba_straight(self):
        out = np.zeros_like(self.buf)
        a = self.buf[:, :, 3]
        nz = a > 1e-6
        out[:, :, 3] = a
        out[:, :, :3][nz] = self.buf[:, :, :3][nz] / a[nz][:, None]
        return np.clip(out, 0, 1)


def rasterize_polygons(subpaths, T, scale, out_w, out_h):
    mask = np.zeros((out_h, out_w), np.uint8)
    for pts, closed in subpaths:
        p = np.c_[pts, np.ones(len(pts))] @ T.T
        poly = np.round(np.c_[p[:, 0] * scale, p[:, 1] * scale]).astype(np.int32)
        if len(poly) >= 3:
            cv2.fillPoly(mask, [poly], 255)
    return mask


def rasterize_stroke(subpaths, T, scale, out_w, out_h, width):
    mask = np.zeros((out_h, out_w), np.uint8)
    half = max(0.35, width * scale / 2.0)
    for pts, closed in subpaths:
        p = np.c_[pts, np.ones(len(pts))] @ T.T
        coords = list(zip((p[:, 0] * scale).tolist(), (p[:, 1] * scale).tolist()))
        if closed and coords[0] != coords[-1]:
            coords.append(coords[0])
        if len(coords) < 2:
            continue
        geom = LineString(coords).buffer(half, cap_style=2, join_style=1, quad_segs=10)
        geoms = [geom] if isinstance(geom, Polygon) else \
            list(geom.geoms) if isinstance(geom, MultiPolygon) else \
            [g for g in getattr(geom, 'geoms', []) if isinstance(g, Polygon)]
        for poly in geoms:
            sub = np.zeros_like(mask)
            cv2.fillPoly(sub, [np.round(np.array(poly.exterior.coords)).astype(np.int32)], 255)
            for hole in poly.interiors:
                cv2.fillPoly(sub, [np.round(np.array(hole.coords)).astype(np.int32)], 0)
            mask = np.maximum(mask, sub)
    return mask


def draw_path(doc, canvas, elem, T, st, scale, out_w, out_h):
    d = elem.attrib.get('d', '')
    if not d:
        return
    subpaths = parse_path(d)

    def paint(mask, ref, op):
        if not ref or ref == 'none' or op <= 0:
            return
        if ref.startswith('url('):
            gid = ref[ref.index('#') + 1:ref.index(')')]
            info = doc.grad_info(gid)
            ys, xs = np.where(mask > 0)
            if not len(ys):
                return
            col = np.zeros((out_h, out_w, 4), np.float32)
            y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
            gx = (np.arange(x0, x1) + 0.5) / scale
            gy = (np.arange(y0, y1) + 0.5) / scale
            PX, PY = np.meshgrid(gx, gy)
            Tinv = np.linalg.inv(T)
            ux = Tinv[0, 0] * PX + Tinv[0, 1] * PY + Tinv[0, 2]
            uy = Tinv[1, 0] * PX + Tinv[1, 1] * PY + Tinv[1, 2]
            col[y0:y1, x0:x1] = eval_gradient(info, ux, uy)
            col[:, :, 3] *= op
            canvas.paint_rgba(mask, col)
        else:
            r, g, b = parse_color(ref)
            canvas.paint_rgba(mask, (r, g, b, op))

    paint(rasterize_polygons(subpaths, T, scale, out_w, out_h), st.get('fill', '#000000'),
          float(st.get('fill-opacity', 1.0)))
    sw = float(st.get('stroke-width', '1'))
    paint(rasterize_stroke(subpaths, T, scale, out_w, out_h, sw), st.get('stroke', 'none'),
          float(st.get('stroke-opacity', 1.0)))


def render(svg_path, out_size=1024, ss=2, only_groups=None):
    doc = SvgDoc(svg_path)
    scale = (out_size * ss) / doc.W
    out_w = int(round(doc.W * scale))
    out_h = int(round(doc.H * scale))
    canvas = Canvas(doc.W, doc.H, scale)

    def walk(elem, T, style):
        tag = elem.tag.replace(SVG_NS, '')
        if tag in ('defs', 'metadata', 'linearGradient', 'radialGradient', 'stop', 'namedview', 'RDF', 'Work'):
            return
        if elem.tag.startswith('{http://sodipodi.sourceforge.net') or \
                elem.tag.startswith('{http://creativecommons.org') or \
                elem.tag.startswith('{http://purl.org'):
            return
        st = dict(style)
        st.update(parse_style(elem.attrib.get('style', '')))
        for k in ('fill', 'fill-opacity', 'stroke', 'stroke-width', 'stroke-opacity', 'display'):
            if k in elem.attrib:
                st[k] = elem.attrib[k]
        if st.get('display') == 'none':
            return
        eid = elem.attrib.get('id', '')
        if only_groups is not None and tag == 'g' and eid in ('layer1', 'layer2', 'layer3') and eid not in only_groups:
            return
        T2 = T @ parse_transform(elem.attrib.get('transform'))
        if tag == 'path':
            draw_path(doc, canvas, elem, T2, st, scale, out_w, out_h)
            return
        for ch in elem:
            walk(ch, T2, st)

    walk(doc.root, np.eye(3), {})
    rgba = canvas.to_rgba_straight()
    img = (rgba * 255.0 + 0.5).astype(np.uint8)
    if ss > 1:
        img = cv2.resize(img, (out_size, out_size), interpolation=cv2.INTER_AREA)
    return img


# --------------------------------------------------------------------------
# Icon parts
# --------------------------------------------------------------------------
def make_plate():
    yy, xx = np.mgrid[0:OUT, 0:OUT].astype(np.float32)
    nx = (xx + 0.5) / OUT
    ny = (yy + 0.5) / OUT
    top = np.array([80, 84, 92], np.float32)
    bot = np.array([22, 21, 24], np.float32)
    v = (1 - ny) ** 1.18
    col = bot[None, None, :] + (top - bot)[None, None, :] * v[:, :, None]
    e = (2 * nx - 1) ** 2
    k = 0.20 * (1 - ny) + 0.34 * ny
    col *= (1 - k * e)[:, :, None]
    q = np.sqrt(((nx - 0.5) / 0.58) ** 2 + ((ny - 0.38) / 0.40) ** 2)
    glow = np.clip(1 - q, 0, 1) ** 2
    bloom = np.array([18, 42, 20], np.float32)
    col = col + bloom[None, None, :] * glow[:, :, None]
    return np.clip(col, 0, 255).astype(np.uint8)


def make_mark():
    img = render(SRC, OUT, ss=2, only_groups=('layer1',))
    alpha = img[:, :, 3]
    ys, xs = np.where(alpha > 8)
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    crop = Image.fromarray(img[y0:y1, x0:x1], 'RGBA')
    w = int(round(crop.width * MARK_H / float(crop.height)))
    crop = crop.resize((w, MARK_H), Image.LANCZOS)
    fg = Image.new('RGBA', (OUT, OUT), (0, 0, 0, 0))
    fg.paste(crop, ((OUT - w) // 2, (OUT - MARK_H) // 2), crop)
    a = np.array(fg).astype(np.float32)
    a[:, :, :3] = 255.0 * np.power(np.clip(a[:, :, :3], 0, 255) / 255.0, LIFT)
    return Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8), 'RGBA')


def main():
    plate = Image.fromarray(make_plate(), 'RGB')
    fg = make_mark()

    comp = plate.convert('RGBA')
    comp.alpha_composite(fg)
    comp = comp.convert('RGB')

    SZ, SS = 144, 8
    start = comp.resize((SZ, SZ), Image.LANCZOS).convert('RGBA')
    mask_big = Image.new('L', (SZ * SS, SZ * SS), 0)
    ImageDraw.Draw(mask_big).rounded_rectangle([0, 0, SZ * SS - 1, SZ * SS - 1], radius=RAD * SS, fill=255)
    start.putalpha(mask_big.resize((SZ, SZ), Image.LANCZOS))

    os.makedirs(os.path.join(ROOT, 'store'), exist_ok=True)
    targets = [
        ('AppScope/resources/base/media/background.png', plate),
        ('AppScope/resources/base/media/foreground.png', fg),
        ('entry/src/main/resources/base/media/background.png', plate),
        ('entry/src/main/resources/base/media/foreground.png', fg),
        ('entry/src/main/resources/base/media/startIcon.png', start),
        ('store/icon_1024.png', comp),
    ]
    for rel, img in targets:
        p = os.path.join(ROOT, rel)
        img.save(p)
        print(rel, img.size, img.mode)


if __name__ == '__main__':
    main()
