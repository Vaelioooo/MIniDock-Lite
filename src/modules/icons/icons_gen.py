#!/usr/bin/env python3
"""MiniDock icon set generator.
Authors icons as SVG path strings on a 24-unit grid, converts them to a compact float table for C (M/L/C/Z only),
and renders a preview sheet with rsvg-convert so the shapes can be checked by eye."""
import math, re, sys, os

K = 0.5522847498

def circ(cx, cy, r):
    return f"M{cx-r} {cy}A{r} {r} 0 1 0 {cx+r} {cy}A{r} {r} 0 1 0 {cx-r} {cy}Z"

def rr(x, y, w, h, r):
    return (f"M{x+r} {y}H{x+w-r}A{r} {r} 0 0 1 {x+w} {y+r}V{y+h-r}A{r} {r} 0 0 1 {x+w-r} {y+h}"
            f"H{x+r}A{r} {r} 0 0 1 {x} {y+h-r}V{y+r}A{r} {r} 0 0 1 {x+r} {y}Z")

def gear():
    cx = cy = 12.0
    ro, ri, n = 9.2, 7.0, 8
    pts = []
    d = ""
    for k in range(n):
        a = math.radians(k * 360 / n - 90)
        hw_o, hw_i = math.radians(10), math.radians(15)
        p = [(ri, a - hw_i), (ro, a - hw_o), (ro, a + hw_o), (ri, a + hw_i)]
        xy = [(cx + r * math.cos(t), cy + r * math.sin(t)) for r, t in p]
        if k == 0:
            d += f"M{xy[0][0]:.2f} {xy[0][1]:.2f}"
        else:
            d += f"A{ri} {ri} 0 0 1 {xy[0][0]:.2f} {xy[0][1]:.2f}"
        d += f"L{xy[1][0]:.2f} {xy[1][1]:.2f}L{xy[2][0]:.2f} {xy[2][1]:.2f}L{xy[3][0]:.2f} {xy[3][1]:.2f}"
    a0 = math.radians(-90 - 15)
    d += f"A{ri} {ri} 0 0 1 {cx + ri*math.cos(a0):.2f} {cy + ri*math.sin(a0):.2f}Z"
    return d + circ(12, 12, 3.1)

F = "F:"   # prefix: filled figure(s)

ICONS = {}
def add(name, *paths):
    ICONS[name] = list(paths)

add("GEN", "M3 6H12.6", "M17.4 6H21", circ(15, 6, 2.4), "M3 12H5.6", "M10.4 12H21", circ(8, 12, 2.4),
    "M3 18H10.6", "M15.4 18H21", circ(13, 18, 2.4))
add("PAINT", "M9.9 11.7C7.7 11.3 5.8 12.8 5.6 15C5.5 16.6 4.8 17.8 3.5 18.6C7 20.8 11.6 20.2 12.7 16C13 14.8 12.7 13.9 11.9 13.1",
    "M10.6 12.2L18.7 4.1A1.9 1.9 0 0 1 21.4 6.8L13.3 14.9")
add("SPARK", "M10.2 5.5C10.8 9.6 12.1 10.9 16.2 11.5C12.1 12.1 10.8 13.4 10.2 17.5C9.6 13.4 8.3 12.1 4.2 11.5C8.3 10.9 9.6 9.6 10.2 5.5Z",
    "M18.4 3.2C18.7 5 19.1 5.4 20.9 5.7C19.1 6 18.7 6.4 18.4 8.2C18.1 6.4 17.7 6 15.9 5.7C17.7 5.4 18.1 5 18.4 3.2Z",
    "M18.4 15.4C18.6 16.6 18.9 16.9 20.1 17.1C18.9 17.3 18.6 17.6 18.4 18.8C18.2 17.6 17.9 17.3 16.7 17.1C17.9 16.9 18.2 16.6 18.4 15.4Z")
add("GRID", *[F + rr(3.5 + i * 6.25, 3.5 + j * 6.25, 4.5, 4.5, 1.3) for j in range(3) for i in range(3)])
add("SHAPES", "M12 3.2L16.5 10.6H7.5Z", circ(7.4, 16.6, 3.7), rr(13, 13, 7.6, 7.6, 2.2))
add("WIDGET", rr(3.5, 3.5, 17, 17, 3.5), "M10.6 3.5V20.5", "M10.6 12H20.5")
add("BAR", rr(3, 4.5, 18, 15, 3.2), "M3 10.2H21", F + circ(6.3, 7.35, 0.8), F + circ(9, 7.35, 0.8), F + circ(17.7, 7.35, 0.8))
add("MENU", rr(4, 3.5, 16, 17, 3.5), F + circ(7.7, 8.5, 0.9), F + circ(7.7, 12, 0.9), F + circ(7.7, 15.5, 0.9),
    "M10.9 8.5H16.3", "M10.9 12H16.3", "M10.9 15.5H14.3")
add("GAUGE", "M5.6 18.4A9 9 0 1 1 18.4 18.4", "M12 12L16.3 7.7", F + circ(12, 12, 1.4), "M12 3.6V5", "M3.8 12H5.2", "M20.2 12H18.8")
add("DISK", "M5.5 3.5H16.3L20.5 7.7V18.5A2 2 0 0 1 18.5 20.5H5.5A2 2 0 0 1 3.5 18.5V5.5A2 2 0 0 1 5.5 3.5Z",
    "M7.8 3.5V8.2H15.2V3.5", "M7 20.5V14H17V20.5")
add("INFO", circ(12, 12, 9), "M12 11V16.5", F + circ(12, 7.9, 1.1))
add("POWER", "M12 3V11.4", "M15.9 6.2A7.6 7.6 0 1 1 8.1 6.2")
add("RESTART", "M20.5 12A8.5 8.5 0 1 1 12 3.5C14.4 3.5 16.6 4.4 18.2 6L20.5 8.3", "M20.5 3.5V8.5H15.5")
add("MOON", "M20 14.3A8.6 8.6 0 1 1 9.7 4A6.7 6.7 0 0 0 20 14.3Z")
add("LOCK", rr(5, 10.5, 14, 10, 2.6), "M8 10.5V7.6A4 4 0 0 1 16 7.6V10.5", F + circ(12, 14.9, 1.15), "M12 15.6V17.8")
add("LOGOUT", "M9.5 20.5H6A2.5 2.5 0 0 1 3.5 18V6A2.5 2.5 0 0 1 6 3.5H9.5", "M16 16.5L20.5 12L16 7.5", "M20.5 12H9.5")
add("GEAR", gear())
add("TRASH", "M4 6.5H20", "M18.5 6.5V19A2 2 0 0 1 16.5 21H7.5A2 2 0 0 1 5.5 19V6.5", "M8.5 6.5V5A2 2 0 0 1 10.5 3H13.5A2 2 0 0 1 15.5 5V6.5", "M10 11V16.5", "M14 11V16.5")
add("CLOSE", "M6 6L18 18", "M18 6L6 18")
add("PLUS", "M12 5V19", "M5 12H19")
add("EDIT", "M16.6 3.6A2.7 2.7 0 0 1 20.4 7.4L8 19.8L3.4 20.6L4.2 16Z", "M14.6 5.6L18.4 9.4")
add("COPY", rr(8.5, 8.5, 12, 12, 2.6), "M5.5 15.5H5A2 2 0 0 1 3 13.5V5A2 2 0 0 1 5 3H13.5A2 2 0 0 1 15.5 5V5.5")
add("PIN", "M12 21V15.5", "M8.6 3.5H15.4L14.7 9.4L17.6 12.4V14.6H6.4V12.4L9.3 9.4Z")
add("FOLDER", "M3.5 7A2 2 0 0 1 5.5 5H9.5L11.5 7.5H18.5A2 2 0 0 1 20.5 9.5V17.5A2 2 0 0 1 18.5 19.5H5.5A2 2 0 0 1 3.5 17.5Z")
add("OPEN", "M10 5H6.5A2.5 2.5 0 0 0 4 7.5V17.5A2.5 2.5 0 0 0 6.5 20H16.5A2.5 2.5 0 0 0 19 17.5V14", "M14 4H20V10", "M20 4L11 13")
add("WINDOW", rr(3.5, 4.5, 17, 15, 2.6), "M3.5 9.5H20.5")
add("KEYBOARD", rr(2.5, 6, 19, 12, 2.6), F + circ(6.5, 10, 0.85), F + circ(10, 10, 0.85), F + circ(14, 10, 0.85), F + circ(17.5, 10, 0.85), "M7.5 14.3H16.5")
add("SMILE", circ(12, 12, 9), "M8.3 14.2C9.2 15.8 10.5 16.5 12 16.5C13.5 16.5 14.8 15.8 15.7 14.2", F + circ(9, 9.8, 1.05), F + circ(15, 9.8, 1.05))
add("IMAGE", rr(3.5, 4.5, 17, 15, 2.6), circ(9, 9.6, 1.5), "M3.8 17L9 12.4L13 16L15.5 13.8L20.2 18")
add("PALETTE", "M12 3.5C7.3 3.5 3.5 7.1 3.5 11.5C3.5 15.9 7.3 19 11 19C12.4 19 13 18.2 13 17.4C13 16.2 12 16 12 14.8C12 13.8 12.8 13.2 13.8 13.2H16.3C18.6 13.2 20.5 12 20.5 10.3C20.5 6.6 16.8 3.5 12 3.5Z",
    F + circ(7.6, 11.2, 1), F + circ(10, 7.5, 1), F + circ(14.4, 7.4, 1))
add("EXPORT", "M12 15V4", "M7.5 8.5L12 4L16.5 8.5", "M4.5 14V18A2 2 0 0 0 6.5 20H17.5A2 2 0 0 0 19.5 18V14")
add("SEARCH", circ(10.5, 10.5, 6.5), "M15.4 15.4L20.5 20.5")
add("TAG", "M3.5 5.5A2 2 0 0 1 5.5 3.5H12L20.3 11.8A2 2 0 0 1 20.3 14.6L14.6 20.3A2 2 0 0 1 11.8 20.3L3.5 12Z", F + circ(7.8, 7.8, 1.2))
add("SPEAKER", "M4 9.5H7.5L12 5.5V18.5L7.5 14.5H4Z", "M15.6 9A4.5 4.5 0 0 1 15.6 15", "M18.4 6.3A8.3 8.3 0 0 1 18.4 17.7")
add("MUTE", "M4 9.5H7.5L12 5.5V18.5L7.5 14.5H4Z", "M16 9.5L21 14.5", "M21 9.5L16 14.5")
add("BT", "M7 7.5L17 16.5L12 20.5V3.5L17 7.5L7 16.5")
add("WIFI", "M3 9.4C8 4.8 16 4.8 21 9.4", "M6 13C9.3 10 14.7 10 18 13", "M9 16.4C10.8 14.8 13.2 14.8 15 16.4", F + circ(12, 19.6, 1.2))
add("LOCATION", "M12 21C12 21 5 14.8 5 9.8A7 7 0 0 1 19 9.8C19 14.8 12 21 12 21Z", circ(12, 9.8, 2.4))
add("SORTUP", "M7 20V4", "M3.5 7.5L7 4L10.5 7.5", "M13.5 6H20.5", "M13.5 11H18.5", "M13.5 16H16.5")
add("SORTDOWN", "M7 4V20", "M3.5 16.5L7 20L10.5 16.5", "M13.5 6H16.5", "M13.5 11H18.5", "M13.5 16H20.5")
add("LIST", F + circ(4.8, 6.5, 0.9), F + circ(4.8, 12, 0.9), F + circ(4.8, 17.5, 0.9), "M8.5 6.5H20.5", "M8.5 12H20.5", "M8.5 17.5H20.5")
add("UNGROUP", rr(3.5, 3.5, 8, 8, 2.2), rr(12.5, 12.5, 8, 8, 2.2), "M14.5 7.5H19", "M16.7 5.3L19 7.5L16.7 9.7", "M9.5 16.5H5", "M7.3 14.3L5 16.5L7.3 18.7")
add("MERGE", rr(3.5, 7.5, 17, 9, 2.6), "M12 7.5V16.5")
add("SWAP", "M4 8H19.5", "M16 4.5L19.5 8L16 11.5", "M20 16H4.5", "M8 12.5L4.5 16L8 19.5")
add("EYE", "M2.5 12C5 7.3 8.3 5.5 12 5.5C15.7 5.5 19 7.3 21.5 12C19 16.7 15.7 18.5 12 18.5C8.3 18.5 5 16.7 2.5 12Z", circ(12, 12, 3))
add("PULSE", "M3 12H7L9.5 5.5L14 18.5L16.5 12H21")
add("CLOCK", circ(12, 12, 9), "M12 7V12L15.5 14.2")
add("LINK", "M10 14A4.5 4.5 0 0 0 16.5 14L19.5 11A4.5 4.5 0 0 0 13 4.5L11.5 6", "M14 10A4.5 4.5 0 0 0 7.5 10L4.5 13A4.5 4.5 0 0 0 11 19.5L12.5 18")
add("NOTE", rr(4.5, 3.5, 15, 17, 2.6), "M8.5 8.5H15.5", "M8.5 12H15.5", "M8.5 15.5H12.5")
add("DOCK", rr(3.5, 4, 17, 16, 3.2), F + rr(7, 14, 10, 3, 1.5))
add("CHECK", "M5 12.5L10 17.5L19 7")
add("BELL", "M6.5 16.5V11A5.5 5.5 0 0 1 17.5 11V16.5L19 18H5Z", "M10 20.5A2.2 2.2 0 0 0 14 20.5")
add("HOME", "M4 11L12 4L20 11", "M6 9.5V19.5H18V9.5", "M10 19.5V14H14V19.5")

NAMES = list(ICONS.keys())

# ---- SVG path -> list of absolute segments (M, L, C, Z) ----
def tokenize(d):
    return re.findall(r"[MmLlHhVvCcSsQqAaZz]|-?\d*\.?\d+(?:e-?\d+)?", d)

def arc_to_beziers(x1, y1, rx, ry, phi, fa, fs, x2, y2):
    if rx == 0 or ry == 0:
        return [("L", x2, y2)]
    phi = math.radians(phi)
    cp, sp = math.cos(phi), math.sin(phi)
    dx, dy = (x1 - x2) / 2, (y1 - y2) / 2
    x1p, y1p = cp * dx + sp * dy, -sp * dx + cp * dy
    rx, ry = abs(rx), abs(ry)
    lam = x1p**2 / rx**2 + y1p**2 / ry**2
    if lam > 1:
        s = math.sqrt(lam); rx *= s; ry *= s
    num = rx**2 * ry**2 - rx**2 * y1p**2 - ry**2 * x1p**2
    den = rx**2 * y1p**2 + ry**2 * x1p**2
    co = math.sqrt(max(0, num / den)) if den else 0
    if fa == fs: co = -co
    cxp, cyp = co * rx * y1p / ry, -co * ry * x1p / rx
    cx = cp * cxp - sp * cyp + (x1 + x2) / 2
    cy = sp * cxp + cp * cyp + (y1 + y2) / 2
    def ang(ux, uy, vx, vy):
        a = math.atan2(ux * vy - uy * vx, ux * vx + uy * vy)
        return a
    th1 = ang(1, 0, (x1p - cxp) / rx, (y1p - cyp) / ry)
    dth = ang((x1p - cxp) / rx, (y1p - cyp) / ry, (-x1p - cxp) / rx, (-y1p - cyp) / ry)
    if not fs and dth > 0: dth -= 2 * math.pi
    elif fs and dth < 0: dth += 2 * math.pi
    n = max(1, int(math.ceil(abs(dth) / (math.pi / 2) - 1e-9)))
    out = []
    d = dth / n
    t = 4 / 3 * math.tan(d / 4)
    a = th1
    for _ in range(n):
        c1, s1 = math.cos(a), math.sin(a)
        c2, s2 = math.cos(a + d), math.sin(a + d)
        p1 = (c1 - t * s1, s1 + t * c1)
        p2 = (c2 + t * s2, s2 - t * c2)
        p3 = (c2, s2)
        pts = []
        for (px, py) in (p1, p2, p3):
            X = cp * rx * px - sp * ry * py + cx
            Y = sp * rx * px + cp * ry * py + cy
            pts.append((X, Y))
        out.append(("C", pts[0][0], pts[0][1], pts[1][0], pts[1][1], pts[2][0], pts[2][1]))
        a += d
    return out

def parse(d):
    tk = tokenize(d); i = 0
    segs = []; cx = cy = sx = sy = 0.0; cmd = None
    def num():
        nonlocal i
        v = float(tk[i]); i += 1; return v
    while i < len(tk):
        if re.match(r"[A-Za-z]", tk[i]): cmd = tk[i]; i += 1
        rel = cmd.islower(); c = cmd.upper()
        if c == "Z":
            segs.append(("Z",)); cx, cy = sx, sy; continue
        if c == "M":
            x, y = num(), num()
            if rel: x += cx; y += cy
            segs.append(("M", x, y)); cx, cy = x, y; sx, sy = x, y
            cmd = "l" if rel else "L"; continue
        if c == "L":
            x, y = num(), num()
            if rel: x += cx; y += cy
            segs.append(("L", x, y)); cx, cy = x, y
        elif c == "H":
            x = num(); x = x + cx if rel else x
            segs.append(("L", x, cy)); cx = x
        elif c == "V":
            y = num(); y = y + cy if rel else y
            segs.append(("L", cx, y)); cy = y
        elif c == "C":
            v = [num() for _ in range(6)]
            if rel: v = [v[0]+cx, v[1]+cy, v[2]+cx, v[3]+cy, v[4]+cx, v[5]+cy]
            segs.append(("C", *v)); cx, cy = v[4], v[5]
        elif c == "A":
            rx, ry, ph, fa, fs, x, y = [num() for _ in range(7)]
            if rel: x += cx; y += cy
            segs += arc_to_beziers(cx, cy, rx, ry, ph, int(fa), int(fs), x, y); cx, cy = x, y
        else:
            raise ValueError(cmd)
    return segs

def figures(paths):
    """-> list of (fill, segs) with one M per figure"""
    out = []
    for p in paths:
        fill = p.startswith(F)
        if fill: p = p[len(F):]
        segs = parse(p)
        cur = []
        for s in segs:
            if s[0] == "M" and cur:
                out.append((fill, cur)); cur = []
            cur.append(s)
        if cur: out.append((fill, cur))
    return out

def to_svg(fig):
    fill, segs = fig
    d = ""
    for s in segs:
        if s[0] == "M": d += f"M{s[1]:.3f} {s[2]:.3f}"
        elif s[0] == "L": d += f"L{s[1]:.3f} {s[2]:.3f}"
        elif s[0] == "C": d += "C" + " ".join(f"{v:.3f}" for v in s[1:])
        else: d += "Z"
    return fill, d

def preview(outpng, names=None, size=72, fg="#1c1c20", bg="#f4f4f6"):
    names = names or NAMES
    cols = 10; pad = 14; lab = 16
    rows = (len(names) + cols - 1) // cols
    W = cols * (size + pad) + pad; H = rows * (size + pad + lab) + pad
    sc = size / 24.0
    body = f'<rect width="{W}" height="{H}" fill="{bg}"/>'
    for n, name in enumerate(names):
        x = pad + (n % cols) * (size + pad); y = pad + (n // cols) * (size + pad + lab)
        g = f'<g transform="translate({x},{y}) scale({sc})" stroke="{fg}" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round" fill="none">'
        for fig in figures(ICONS[name]):
            fill, d = to_svg(fig)
            if fill: g += f'<path d="{d}" fill="{fg}" stroke="none"/>'
            else: g += f'<path d="{d}"/>'
        g += "</g>"
        body += g + f'<text x="{x}" y="{y+size+12}" font-size="10" font-family="sans-serif" fill="#555">{name}</text>'
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">{body}</svg>'
    open(outpng + ".svg", "w").write(svg)
    os.system(f"rsvg-convert -o {outpng} {outpng}.svg")

def emit_c(path):
    # op codes: 1 M x y, 2 L x y, 3 C x1 y1 x2 y2 x y, 4 Z, 5 figure is filled (precedes its M), 0 end
    lines = []
    lines.append("/* GENERATED by icons_gen.py - the MiniDock icon set (24-unit grid, M/L/C/Z figures). Do not edit by hand. */")
    lines.append("enum {")
    for i, n in enumerate(NAMES): lines.append(f"    IC_{n} = {i},")
    lines.append(f"    IC_COUNT = {len(NAMES)}")
    lines.append("};")
    for n in NAMES:
        vals = []
        for fill, segs in figures(ICONS[n]):
            if fill: vals.append("5")
            for s in segs:
                if s[0] == "M": vals += ["1", f"{s[1]:.2f}f", f"{s[2]:.2f}f"]
                elif s[0] == "L": vals += ["2", f"{s[1]:.2f}f", f"{s[2]:.2f}f"]
                elif s[0] == "C": vals += ["3"] + [f"{v:.2f}f" for v in s[1:]]
                else: vals.append("4")
        vals.append("0")
        # wrap
        body = ""; ln = "   "
        for v in vals:
            if len(ln) + len(v) > 150: body += ln + "\n"; ln = "   "
            ln += " " + v + ","
        body += ln
        lines.append(f"static const float k_ic_{n}[] = {{\n{body}\n}};")
    lines.append("static const float *const k_icTab[IC_COUNT] = {")
    lines.append("    " + ", ".join(f"k_ic_{n}" for n in NAMES))
    lines.append("};")
    open(path, "w").write("\n".join(lines) + "\n")

if __name__ == "__main__":
    out = sys.argv[1]
    preview(os.path.join(out, "preview.png"))
    emit_c(os.path.join(out, "icons_data.h"))
    print(len(NAMES), "icons")
