"""Printable A4 ortho sheets of SKM_UEFN_Mannequin, re-proportioned to a target head count.

Input is the measured reference data in riferimento_uefn/ (exported from the mesh, never estimated).
The silhouette is the union of per-bone 2D convex hulls of the LOD0 vertices: blocky on purpose,
it is a guide for a rough sketch, not a render.

Re-proportioning: total height stays the measured UEFN height (capsule unchanged). The head above
the chin is scaled uniformly so that height / head = HEADS; everything below the chin is scaled
vertically to fit. Chin height is read from the front profile of the mesh.

Usage: python fogli_orto_uefn.py --heads 6.7 --out <dir>
"""
import argparse, csv, json, os
from collections import defaultdict
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
REF = os.path.join(HERE, "riferimento_uefn")
DPI = 300
PX_PER_CM = DPI / 2.54
A4P, A4L = (2480, 3508), (3508, 2480)
FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"


def font(sz):
    try:
        return ImageFont.truetype(FONT, sz)
    except OSError:
        return ImageFont.load_default()


def hull(pts):
    pts = sorted(set(pts))
    if len(pts) < 3:
        return pts
    def cross(o, a, b):
        return (a[0]-o[0])*(b[1]-o[1]) - (a[1]-o[1])*(b[0]-o[0])
    lo, up = [], []
    for p in pts:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p) <= 0:
            lo.pop()
        lo.append(p)
    for p in reversed(pts):
        while len(up) >= 2 and cross(up[-2], up[-1], p) <= 0:
            up.pop()
        up.append(p)
    return lo[:-1] + up[:-1]


def load():
    verts = [(float(r["x"]), float(r["y"]), float(r["z"]), r["bone"])
             for r in csv.DictReader(open(os.path.join(REF, "vertici_uefn.csv")))]
    bones = json.load(open(os.path.join(REF, "ossa_uefn.json")))["bones"]
    return verts, bones


def chin_z(verts, bones):
    # Front of the face (+Y is forward) near the centre line. Starting at the head bone
    # (jaw level) and walking down, the chin is the first slice where the front profile falls
    # back behind the face plane by more than half the face depth: that is the neck.
    hz = next(b for b in bones if b["name"] == "head")
    zh = hz["component_cm"][2] if "component_cm" in hz else hz["location_cs"][2]
    face = [v[1] for v in verts if abs(v[0]) < 4.0 and zh <= v[2] <= zh + 8]
    fy = max(face)
    # The mannequin is low-poly, so single slices are noisy: the neck starts at the first of
    # three consecutive 1 cm slices whose front lies behind half the face depth.
    run, z = 0, zh
    while z > zh - 20:
        s = [v[1] for v in verts if abs(v[0]) < 4.0 and z - 1.0 <= v[2] < z]
        run = run + 1 if (s and max(s) < fy * 0.5) else 0
        if run == 3:
            return z + 2.0
        z -= 1.0
    raise RuntimeError("chin not found")


def reproportion(verts, bones, heads):
    top = max(v[2] for v in verts)
    bot = min(v[2] for v in verts)
    H = top - bot
    c = chin_z(verts, bones)
    head_h = top - c
    new_head = H / heads
    s = new_head / head_h
    c_new = top - new_head
    k = (c_new - bot) / (c - bot)
    hy = sum(v[1] for v in verts if v[3] == "head") / max(1, sum(1 for v in verts if v[3] == "head"))
    out = []
    for x, y, z, b in verts:
        if z >= c:
            out.append((x*s, hy + (y-hy)*s, c_new + (z-c)*s, b))
        else:
            out.append((x, y, bot + (z-bot)*k, b))
    info = dict(height=H, chin=c, head_h=head_h, heads_orig=H/head_h, new_head=new_head,
                head_scale=s, body_scale_z=k, chin_new=c_new, bottom=bot, top=top)
    return out, info


def silhouettes(verts, axis):
    groups = defaultdict(list)
    for x, y, z, b in verts:
        h = x if axis == "front" else y
        groups[b].append((h, z))
    return [hull(p) for p in groups.values() if len(p) >= 3]


def draw_body(d, verts, axis, ox, oy, scale, fill, outline=None, flip=False):
    # ox, oy: page pixel of model (0, ground). Front view: viewer looks at the face (+Y towards
    # the viewer), so model +X (left side) is on the viewer's right. Side view: face to the right.
    for poly in silhouettes(verts, axis):
        pts = [(ox + h*scale*(-1 if flip else 1), oy - z*scale) for h, z in poly]
        d.polygon(pts, fill=fill, outline=outline)


def head_lines(d, info, ox0, ox1, oy, scale, f, heads):
    hh = info["new_head"]
    n = int(heads) + 1
    for i in range(n + 1):
        z = info["top"] - i*hh
        if z < info["bottom"] - 0.01:
            break
        y = oy - z*scale
        d.line([(ox0, y), (ox1, y)], fill=(70, 120, 220), width=3)
        d.text((ox1 + 10, y - 20), f"{i}", fill=(70, 120, 220), font=f)
    yb = oy - info["bottom"]*scale
    d.line([(ox0, yb), (ox1, yb)], fill=(0, 0, 0), width=4)


def scale_bar(d, x, y, f):
    L = int(5*PX_PER_CM)
    d.rectangle([x, y, x+L, y+18], outline=0, width=3)
    for i in range(6):
        xx = x + int(i*PX_PER_CM)
        d.line([(xx, y), (xx, y+30)], fill=0, width=3)
    d.text((x, y+36), "5 cm reali: controlla col righello dopo la stampa (stampa al 100%)", fill=0, font=f)


def page_body_portrait(new, info, heads, ratio):
    img = Image.new("RGB", A4P, "white"); d = ImageDraw.Draw(img)
    f, fs = font(44), font(34)
    sc = PX_PER_CM / ratio
    oy = A4P[1] - 330
    xf = 1000          # front centre
    xs = 2150          # side centre
    head_lines(d, info, 120, A4P[0]-170, oy, sc, fs, heads)
    draw_body(d, new, "front", xf, oy, sc, (205, 205, 205), (150, 150, 150))
    draw_body(d, new, "side", xs, oy, sc, (205, 205, 205), (150, 150, 150))
    d.text((120, 70), f"Manichino UEFN riproporzionato: {heads:g} teste   scala 1:{ratio}", fill=0, font=f)
    d.text((120, 130), f"Fronte (sinistra) e profilo (destra, guarda a destra). Altezza {info['height']:.1f} cm, testa {info['new_head']:.1f} cm. Linee blu = 1 testa.", fill=0, font=fs)
    d.text((120, 175), "Sagoma grigia chiara per disegnarci sopra. Proporzione Link stimata da render in prospettiva: approssimata.", fill=(160, 0, 0), font=fs)
    scale_bar(d, 120, A4P[1]-200, fs)
    return img


def page_compare(verts, new, info, heads, ratio):
    img = Image.new("RGB", A4L, "white"); d = ImageDraw.Draw(img)
    f, fs = font(44), font(32)
    sc = PX_PER_CM / ratio
    oy = A4L[1] - 300
    cols = [(700, "front", verts, "UEFN misurato"), (1550, "side", verts, ""),
            (2350, "front", new, f"Riproporzionato {heads:g} teste"), (3150, "side", new, "")]
    for x, ax, vv, label in cols:
        draw_body(d, vv, ax, x, oy, sc, (200, 200, 200), (120, 120, 120))
        if label:
            d.text((x - 300, oy + 40), label, fill=0, font=f)
    d.text((100, 60), f"Confronto, scala 1:{ratio}", fill=0, font=f)
    d.text((100, 120), (f"UEFN: altezza {info['height']:.1f} cm, testa {info['head_h']:.1f} cm (mento z {info['chin']:.1f}), "
                        f"{info['heads_orig']:.2f} teste.  Nuovo: testa {info['new_head']:.1f} cm "
                        f"(x{info['head_scale']:.3f} uniforme), corpo sotto il mento x{info['body_scale_z']:.3f} in altezza."),
           fill=0, font=fs)
    scale_bar(d, 100, A4L[1]-190, fs)
    return img


def page_head(new, info, heads, ratio, eye_frac):
    img = Image.new("RGB", A4P, "white"); d = ImageDraw.Draw(img)
    f, fs = font(44), font(34)
    sc = PX_PER_CM / ratio
    head = [v for v in new if v[3] in ("head", "neck_01", "neck_02")]   # head and neck only
    zc = info["chin_new"]
    oy = 2300 + zc*sc      # page y of model z=0, chin at page y 2300
    xf, xs = 640, 1780
    draw_body(d, head, "front", xf, oy, sc, (215, 215, 215), (150, 150, 150))
    draw_body(d, head, "side", xs, oy, sc, (215, 215, 215), (150, 150, 150))
    hh = info["new_head"]
    lines = [(0.0, "mento"), (eye_frac*0.5, "bocca (circa)"), (eye_frac*0.62, ""),
             (eye_frac*0.70, "base del naso (circa)"), (eye_frac, "linea occhi"), (1.0, "cima testa")]
    for frac, label in lines:
        if not label:
            continue
        y = oy - (zc + frac*hh)*sc
        d.line([(150, y), (A4P[0]-150, y)], fill=(70, 120, 220), width=3)
        d.text((A4P[0]-560, y-44), label, fill=(70, 120, 220), font=fs)
    d.line([(xf, oy - (zc + 1.05*hh)*sc), (xf, oy - (zc - 0.3*hh)*sc)], fill=(220, 120, 70), width=2)
    d.text((150, 70), f"Testa riproporzionata, scala 1:{ratio}   (testa {hh:.1f} cm)", fill=0, font=f)
    d.text((150, 130), "Fronte e profilo. Linea arancio = asse di simmetria. La sagoma e la scatola del template UEFN, non la forma finale.", fill=0, font=fs)
    d.text((150, 175), f"Linea occhi al {eye_frac*100:.0f}% dell'altezza testa dal mento (da Link, approssimata); bocca e naso sono solo guida.", fill=(160, 0, 0), font=fs)
    scale_bar(d, 150, A4P[1]-200, fs)
    return img


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--heads", type=float, default=6.7)
    ap.add_argument("--eye", type=float, default=0.36, help="eye line, fraction of head height from chin")
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    verts, bones = load()
    new, info = reproportion(verts, bones, a.heads)
    os.makedirs(a.out, exist_ok=True)
    pages = [page_body_portrait(new, info, a.heads, 8), page_compare(verts, new, info, a.heads, 10),
             page_head(new, info, a.heads, 2, a.eye)]
    pdf = os.path.join(a.out, f"UEFN_orto_{a.heads:g}teste.pdf")
    pages[0].save(pdf, save_all=True, append_images=pages[1:], resolution=DPI)
    for i, p in enumerate(pages, 1):
        p.save(os.path.join(a.out, f"UEFN_orto_{a.heads:g}teste_p{i}.png"), dpi=(DPI, DPI))
    json.dump(info, open(os.path.join(a.out, f"UEFN_orto_{a.heads:g}teste_misure.json"), "w"), indent=2)
    print(json.dumps(info, indent=2))


if __name__ == "__main__":
    main()
