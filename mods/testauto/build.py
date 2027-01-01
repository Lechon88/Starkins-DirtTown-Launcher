"""Starkins Test-Auto: erzeugt Modell, Mod-Dateien, Paket und Vorschaubild.

    python mods/testauto/build.py

Benoetigt numpy und Pillow (nur fuer das Vorschaubild). Koordinaten in Metern,
X links, Y oben, Z vorne, Boden bei Y = 0.
"""
from collections import defaultdict
from pathlib import Path
import math, struct, zipfile

ROOT = Path(__file__).resolve().parent
REPO = ROOT.parents[1]
OUT = ROOT / "out" / "starkins_testauto"
VERSION = "0.1.0"
ZIP = REPO / f"packages/testauto/v{VERSION}/Starkins_TestAuto_v{VERSION}.zip"
ART = REPO / "art/testauto-v010.png"

ORANGE = (228, 110, 30, 255); DARK = (30, 36, 42, 255); RUBBER = (22, 24, 26, 255)
STEEL = (70, 82, 90, 255); SILVER = (190, 198, 200, 255); WHITE = (250, 246, 222, 255)
RED = (200, 32, 26, 255); TEAL = (25, 151, 145, 255)

R, W, TRACK, AXLE = .34, .22, 1.44, 1.22      # wheel radius, width, track, axle z
parts, geom = [], defaultdict(list)


def part(name, at=(0, 0, 0), parent=-1):
    parts.append((name, parent, at))
    return len(parts) - 1


def sub(a, b): return tuple(x - y for x, y in zip(a, b))
def cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])


def tri(p, a, b, c, col):
    n = cross(sub(b, a), sub(c, a)); l = math.sqrt(sum(x*x for x in n))
    for v in (a, b, c): geom[p].append((*v, *(x/l for x in n), *col))


def quad(p, a, b, c, d, col): tri(p, a, b, c, col); tri(p, a, c, d, col)


def prism(p, x0, x1, side, col):
    """Extrude a convex [z, y] outline across X, wound outward."""
    area = sum(a[0]*b[1]-b[0]*a[1] for a, b in zip(side, side[1:]+side[:1]))
    if area > 0: side = side[::-1]
    l = [(x1, y, z) for z, y in side]; r = [(x0, y, z) for z, y in side]
    for i in range(1, len(side)-1):
        tri(p, l[0], l[i], l[i+1], col); tri(p, r[0], r[i+1], r[i], col)
    for i in range(len(side)):
        j = (i+1) % len(side); quad(p, l[i], r[i], r[j], l[j], col)


def box(p, at, half, col):
    (x, y, z), (a, b, c) = at, half
    prism(p, x-a, x+a, [(z-c, y-b), (z+c, y-b), (z+c, y+b), (z-c, y+b)], col)


def cyl(p, x0, x1, r, col, n=24, y=0, z=0):
    prism(p, x0, x1, [(z+r*math.cos(2*math.pi*i/n), y+r*math.sin(2*math.pi*i/n)) for i in range(n)], col)


# --- body ---------------------------------------------------------------
f = part("frame")
box(f, (0, .36, 0), (.55, .08, 1.72), DARK)                       # chassis
box(f, (0, .50, 0), (.76, .08, .80), ORANGE)                      # sills
prism(f, -.60, .60, [(.72, .44), (1.74, .44), (1.78, .66), (1.70, .76), (.72, .88)], ORANGE)   # bonnet
box(f, (0, .66, -1.24), (.60, .20, .50), ORANGE)                  # boot
for s in (-1, 1):
    box(f, (s*.74, .70, -.04), (.035, .14, .74), ORANGE)          # doors
    box(f, (s*.779, .67, -.04), (.006, .03, .70), TEAL)           # stripe
    for z in (-AXLE, AXLE):                                       # mudguards, clear of the tyre
        prism(f, s*.72-.14, s*.72+.14, [(z-.48, .80), (z+.48, .80), (z+.40, .87), (z-.40, .87)], ORANGE)
    # pillars: windscreen, rear
    prism(f, s*.71-.03, s*.71+.03, [(.72, .84), (.66, .84), (.34, 1.38), (.40, 1.38)], DARK)
    prism(f, s*.71-.03, s*.71+.03, [(-.72, .84), (-.78, .84), (-.66, 1.38), (-.60, 1.38)], DARK)
    box(f, (s*.44, .63, 1.775), (.10, .05, .022), WHITE)          # lights
    box(f, (s*.48, .72, -1.745), (.09, .05, .012), RED)
    box(f, (s*.36, .60, -.28), (.22, .05, .24), STEEL)            # seats
    box(f, (s*.36, .84, -.50), (.22, .22, .05), STEEL)
box(f, (0, 1.41, -.13), (.76, .035, .56), ORANGE)                 # roof
box(f, (0, .80, .66), (.70, .07, .08), DARK)                      # dashboard
box(f, (0, .44, 1.80), (.72, .07, .05), SILVER)                   # bumpers
box(f, (0, .44, -1.78), (.72, .07, .05), SILVER)
box(f, (0, .55, 1.782), (.26, .05, .012), DARK)                   # grille
for i in range(16):                                               # steering wheel (left seat)
    a, b = 2*math.pi*i/16, 2*math.pi*(i+1)/16
    ring = lambda t, r: (.36+r*math.cos(t), .86+r*math.sin(t))
    (x0, y0), (x1, y1), (x2, y2), (x3, y3) = ring(a, .17), ring(b, .17), ring(b, .13), ring(a, .13)
    quad(f, (x0, y0, .44), (x3, y3, .44), (x2, y2, .44), (x1, y1, .44), RUBBER)
    quad(f, (x0, y0, .46), (x1, y1, .46), (x2, y2, .46), (x3, y3, .46), RUBBER)
box(f, (.36, .86, .45), (.14, .018, .008), RUBBER)
box(f, (.36, .84, .54), (.02, .02, .09), DARK)

# --- wheels: root level, own origin on the hub, same on both faces ------
HUBS = [("wheel_fr", -1, 1), ("wheel_fl", 1, 1), ("wheel_rr", -1, -1), ("wheel_rl", 1, -1)]
for name, sx, sz in HUBS:
    w = part(name, (sx*TRACK/2, R, sz*AXLE)); h = W/2
    cyl(w, -h, h, R, RUBBER, 28)
    cyl(w, -h-.006, h+.006, .21, SILVER, 20)
    for k in range(5):                                            # holes show that it turns
        a = 2*math.pi*k/5
        cyl(w, -h-.010, h+.010, .045, DARK, 8, .13*math.sin(a), .13*math.cos(a))
    cyl(w, -h-.016, h+.016, .045, ORANGE, 10)


def write_mesh(path):
    vv, ii, gg = [], [], []
    for i in range(len(parts)):
        idx, start, v0 = {}, len(ii), len(vv)
        for v in geom[i]:
            if v not in idx: idx[v] = len(idx); vv.append(v)
            ii.append(idx[v])
        gg.append((i, 10, start, len(ii)-start, v0))              # 10: baked vertex colours
    b = bytearray(struct.pack("<4s5I", b"DIGM", 2, len(parts), len(gg), len(vv), len(ii)))
    for n, parent, at in parts: b += struct.pack("<32si7f", n.encode(), parent, *at, 0, 0, 0, 1)
    for g in gg: b += struct.pack("<5I", *g)
    for v in vv: b += struct.pack("<6f4B", *v)
    b += struct.pack("<%dI" % len(ii), *ii)
    path.write_bytes(b)
    print(path.name, len(parts), "parts", len(ii)//3, "triangles", len(b), "bytes")


def preview(path):
    import numpy as np
    from PIL import Image
    S = 2; w, h = 1280*S, 590*S
    V = np.array([0.80, 0.42, 1.0]); V /= np.linalg.norm(V)       # toward the camera
    right = np.cross([0, 1, 0], V); right /= np.linalg.norm(right); up = np.cross(V, right)
    sun = np.array([.55, 1.0, .35]); sun /= np.linalg.norm(sun)
    scale = h/2.75; mid = np.array([0, .66, 0])
    img = np.zeros((h, w, 3)); img[:] = np.linspace([196, 214, 224], [150, 166, 168], h)[:, None]
    zb = np.full((h, w), -1e9)
    def draw(p, col, shade, depth=True):
        q = p-mid; x = w/2+q@right*scale; y = h/2-q@up*scale; z = q@V
        x0, x1 = max(0, int(x.min())), min(w, int(x.max())+2); y0, y1 = max(0, int(y.min())), min(h, int(y.max())+2)
        if x0 >= x1 or y0 >= y1: return
        X, Y = np.meshgrid(np.arange(x0, x1)+.5, np.arange(y0, y1)+.5)
        d = (x[1]-x[0])*(y[2]-y[0])-(x[2]-x[0])*(y[1]-y[0])
        if abs(d) < 1e-9: return
        b = ((X-x[0])*(y[2]-y[0])-(x[2]-x[0])*(Y-y[0]))/d; c = ((x[1]-x[0])*(Y-y[0])-(X-x[0])*(y[1]-y[0]))/d
        m = (b >= 0) & (c >= 0) & (b+c <= 1)
        if not depth:
            img[y0:y1, x0:x1][m] = col; return
        Z = z[0]+b*(z[1]-z[0])+c*(z[2]-z[0]); m &= Z > zb[y0:y1, x0:x1]
        zb[y0:y1, x0:x1][m] = Z[m]; img[y0:y1, x0:x1][m] = np.array(col)*shade
    tris = []
    for i, (_, _, at) in enumerate(parts):
        g = geom[i]
        for k in range(0, len(g), 3):
            P = np.array([v[:3] for v in g[k:k+3]])+at; tris.append((P, np.array(g[k][3:6]), g[k][6:9]))
    for P, n, c in tris:                                          # flat shadow on the ground
        Q = P-np.outer(P[:, 1]/sun[1], sun); draw(Q, (112, 126, 128), 1, False)
    for P, n, c in tris:
        if n@V > 0: draw(P, c, .48+.62*max(0, n@sun))             # back faces culled, as in the game
    Image.fromarray(np.clip(img, 0, 255).astype("uint8")).resize((1280, 590), Image.LANCZOS).save(path, optimize=True)


OUT.mkdir(parents=True, exist_ok=True)
for name in ("mod.toml", "testauto.toml", "testauto_rig.toml"):
    (OUT/name).write_bytes((ROOT/name).read_bytes().replace(b"\r\n", b"\n"))
write_mesh(OUT/"testauto.mesh")
preview(ART)
ZIP.parent.mkdir(parents=True, exist_ok=True)
with zipfile.ZipFile(ZIP, "w", zipfile.ZIP_DEFLATED) as z:
    for p in sorted(OUT.iterdir()):
        i = zipfile.ZipInfo("starkins_testauto/"+p.name, (1980, 1, 1, 0, 0, 0)); i.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(i, p.read_bytes())
print(ZIP.relative_to(REPO), ZIP.stat().st_size, "bytes")
