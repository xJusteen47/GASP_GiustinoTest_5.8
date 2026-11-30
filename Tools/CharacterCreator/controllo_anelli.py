"""Controllo degli anelli del character creator (contratto F0, sezione 3).

Uso (Blender 4.2+ o bpy):
    blender --background file.blend --python controllo_anelli.py -- [--tol 0.0001] [--band 2] [--out report.json]
Ogni oggetto mesh visibile è un pezzo (zona o variante). Le varianti della stessa zona hanno il prefisso della zona
(es. Naso_A, Naso_B). Si controllano tutte le coppie di pezzi di zone diverse che condividono un anello.

Per ogni anello (vertici di bordo che coincidono tra due pezzi):
  - stesso numero di vertici su tutte le varianti della coppia di zone;
  - posizioni coincidenti (tolleranza --tol, unità della scena);
  - normali entro 2 gradi; UV uguali (se entrambi hanno UV);
  - pesi uguali per gruppi di vertici con lo stesso nome;
  - shape key: quelle che iniziano con la zona del pezzo ("Naso_...") sono LOCALI e devono essere zero sull'anello
    e sulla fascia di raccordo (--band loop dall'anello); le altre sono GLOBALI e devono avere lo stesso delta
    sui vertici dell'anello in entrambi i pezzi.
Bordi aperti che non combaciano con nessun pezzo: elencati (ammessi solo collo e interno bocca).
Esce con codice 1 se c'è almeno un errore.
"""
import bpy, bmesh, sys, json, math
from collections import defaultdict
from mathutils import kdtree

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
def arg(name, default):
    return type(default)(argv[argv.index(name) + 1]) if name in argv else default
TOL = arg("--tol", 0.0001)
BAND = arg("--band", 2)
OUT = arg("--out", "")

def zone_of(name):
    return name.split("_")[0]

def piece_data(o):
    me = o.data
    bm = bmesh.new(); bm.from_mesh(me); bm.verts.ensure_lookup_table()
    border = sorted({v.index for e in bm.edges if e.is_boundary for v in e.verts})
    # fascia di raccordo: BAND anelli topologici dentro il bordo
    band = set(border); front = set(border)
    for _ in range(BAND):
        nxt = set()
        for i in front:
            for e in bm.verts[i].link_edges:
                j = e.other_vert(bm.verts[i]).index
                if j not in band: nxt.add(j)
        band |= nxt; front = nxt
    uv = {}
    if me.uv_layers.active:
        lay = me.uv_layers.active.data
        for loop in me.loops:
            uv.setdefault(loop.vertex_index, []).append(tuple(lay[loop.index].uv))
    groups = {g.index: g.name for g in o.vertex_groups}
    w = {v.index: {groups[g.group]: g.weight for g in v.groups if g.group in groups} for v in me.vertices}
    keys = {}
    if me.shape_keys:
        basis = me.shape_keys.reference_key.data
        for kb in me.shape_keys.key_blocks[1:]:
            keys[kb.name] = [(kb.data[i].co - basis[i].co) for i in range(len(me.vertices))]
    co = [o.matrix_world @ v.co for v in me.vertices]
    # normali come le vede il motore: media delle normali d'angolo (comprese le custom split normals)
    acc = [None] * len(me.vertices)
    cn = me.corner_normals if hasattr(me, "corner_normals") else None
    for loop in me.loops:
        n = (cn[loop.index].vector if cn is not None else loop.normal).copy()
        acc[loop.vertex_index] = n if acc[loop.vertex_index] is None else acc[loop.vertex_index] + n
    nrm = [(o.matrix_world.to_3x3() @ (acc[i] if acc[i] is not None else v.normal)).normalized() for i, v in enumerate(me.vertices)]
    bm.free()
    return dict(name=o.name, zone=zone_of(o.name), border=border, band=band, uv=uv, w=w, keys=keys, co=co, nrm=nrm)

pieces = [piece_data(o) for o in bpy.context.scene.objects if o.type == "MESH" and o.visible_get()]
errors, rings, matched = [], defaultdict(dict), defaultdict(set)

for a in pieces:
    kd = kdtree.KDTree(len(a["border"]))
    for i in a["border"]: kd.insert(a["co"][i], i)
    kd.balance()
    for b in pieces:
        if b["zone"] == a["zone"] or a["name"] >= b["name"]:
            continue
        pairs = []
        for j in b["border"]:
            co, i, d = kd.find(b["co"][j])
            if d is not None and d <= TOL * 10:
                pairs.append((i, j, d))
        if not pairs:
            continue
        key = tuple(sorted((a["zone"], b["zone"])))
        rings[key][(a["name"], b["name"])] = len(pairs)
        matched[a["name"]].update(p[0] for p in pairs); matched[b["name"]].update(p[1] for p in pairs)
        tag = f"{a['name']}|{b['name']}"
        dmax = max(p[2] for p in pairs)
        if dmax > TOL: errors.append(f"{tag}: posizione fuori tolleranza ({dmax:.6f})")
        nmax = max(math.degrees(a["nrm"][i].angle(b["nrm"][j], 0)) for i, j, _ in pairs)
        if nmax > 2.0: errors.append(f"{tag}: normali diverse fino a {nmax:.1f} gradi")
        for i, j, _ in pairs:
            if a["uv"].get(i) and b["uv"].get(j):
                ua, ub = set(map(lambda t: (round(t[0], 4), round(t[1], 4)), a["uv"][i])), set(map(lambda t: (round(t[0], 4), round(t[1], 4)), b["uv"][j]))
                if not ua & ub:
                    errors.append(f"{tag}: UV diverse sull'anello (vertice {i})"); break
        for i, j, _ in pairs:
            wa, wb = a["w"][i], b["w"][j]
            if any(abs(wa.get(g, 0) - wb.get(g, 0)) > 0.001 for g in set(wa) | set(wb)):
                errors.append(f"{tag}: pesi diversi sull'anello (vertice {i})"); break
        for p, idx in ((a, [x[0] for x in pairs]), (b, [x[1] for x in pairs])):
            for kname, delta in p["keys"].items():
                if kname.startswith(p["zone"] + "_"):
                    bad = max((delta[i].length for i in p["band"]), default=0)
                    if bad > TOL: errors.append(f"{p['name']}: morph locale {kname} muove anello/raccordo ({bad:.6f})")
        for kname in set(a["keys"]) & set(b["keys"]):
            if kname.startswith(a["zone"] + "_") or kname.startswith(b["zone"] + "_"): continue
            dd = max((a["keys"][kname][i] - b["keys"][kname][j]).length for i, j, _ in pairs)
            if dd > TOL: errors.append(f"{tag}: morph globale {kname} diverso sull'anello ({dd:.6f})")
        for kname in set(a["keys"]) ^ set(b["keys"]):
            if not (kname.startswith(a["zone"] + "_") or kname.startswith(b["zone"] + "_")):
                errors.append(f"{tag}: morph globale {kname} presente solo su un lato")

for key, d in rings.items():
    if len(set(d.values())) > 1:
        errors.append(f"anello {key[0]}-{key[1]}: numero di vertici diverso tra varianti {d}")

open_borders = {p["name"]: len(set(p["border"]) - matched[p["name"]]) for p in pieces}
open_borders = {k: v for k, v in open_borders.items() if v}
errors = list(dict.fromkeys(errors))
report = dict(tolleranza=TOL, fascia=BAND, pezzi=[p["name"] for p in pieces],
              anelli={f"{k[0]}-{k[1]}": {f"{a}|{b}": n for (a, b), n in d.items()} for k, d in rings.items()},
              bordi_aperti=open_borders, errori=errors, esito="OK" if not errors else "ERRORI")
print(json.dumps(report, indent=1, ensure_ascii=False))
if OUT: json.dump(report, open(OUT, "w"), indent=1, ensure_ascii=False)
if errors and bpy.app.background: sys.exit(1)
