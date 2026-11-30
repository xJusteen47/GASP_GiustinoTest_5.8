"""k7xp3p follow-up: hitbox spheres vs the greybox hand sword per frame, and facing yaw per frame (reads cap2/<seq>/frames.jsonl)."""
import json, math, sys, os

root = sys.argv[1]


def seg_dist(p, a, u, L):
    ap = [p[i] - a[i] for i in range(3)]
    t = max(0.0, min(L, sum(ap[i] * u[i] for i in range(3))))
    q = [a[i] + u[i] * t for i in range(3)]
    return math.dist(p, q), t


def rows(seq):
    return [json.loads(l) for l in open(os.path.join(root, seq, 'frames.jsonl'))]


def blade(seq):
    R = rows(seq)
    by = {r['f']: r for r in R}
    print(f'== {seq}: active hitbox spheres vs blade (dist = centre to blade segment minus radius; <=0 = the blade is inside the sphere)')
    for r in R:
        hb = [h for h in (r.get('hb') or []) if h.get('f') == 0]
        if not hb:
            continue
        yaw = math.radians(r['yaw'][0])
        right = (-math.sin(yaw), math.cos(yaw), 0.0)
        out = []
        for lag in (0, 1):
            s = (by.get(r['f'] + lag) or {}).get('sword')
            if not s:
                out.append(f'lag{lag}: no sword')
                continue
            a, u, L = s
            parts = []
            for h in hb:
                d, t = seg_dist(h['c'], a, u, L)
                parts.append(f"{d - h['e'][0]:+.0f}")
            out.append(f"sword f{r['f'] + lag}: " + ' '.join(parts))
        s = r.get('sword')
        lat_h = [sum((h['c'][i] - r['loc'][i]) * right[i] for i in range(3)) for h in hb]
        lat_s = None
        if s:
            mid = [s[0][i] + s[1][i] * s[2] * 0.6 for i in range(3)]
            lat_s = sum((mid[i] - r['loc'][i]) * right[i] for i in range(3))
        print(f"  v{r['f']}: {len(hb)} spheres r {[h['e'][0] for h in hb]} | " + ' | '.join(out)
              + f" | lateral (cm right of the body axis): spheres {[round(v) for v in lat_h]}, blade 60% {None if lat_s is None else round(lat_s)}")


def turn(seq):
    R = rows(seq)
    print(f'== {seq}: facing yaw (actor) per frame, from the press; changes only')
    prev = None
    for r in R:
        y = r['yaw'][0]
        held = (r.get('combat') or {}).get('heldButtons')
        m = r.get('montage')
        if prev is None or abs(y - prev) > 0.05 or r['f'] in (20, 79, 80, 81, 82, 83):
            print(f"  v{r['f']} yaw {y:.2f} held {held} montage {m}")
        prev = y


for s in ('fs_tap', 'fs_air'):
    if os.path.exists(os.path.join(root, s)):
        blade(s)
for s in ('fs_turn90', 'fs_turn20', 'fs_turn_charge', 'fs_tap'):
    if os.path.exists(os.path.join(root, s)):
        turn(s)
