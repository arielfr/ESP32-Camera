"""Minimal STEP (AP214) reader: world-space bounding boxes per product and
circle radii per product, following the assembly transforms.

Used to take the XIAO ESP32-S3 Sense and camera dimensions from Seeed's
official 3D model (see models/README.md). Usage:
    python3 step_bbox.py model.step              # bounding box of every part
    python3 step_bbox.py model.step "Camer"      # parts matching a name + circles
Bounding boxes include B-spline control points, so curved parts can read a
little large; flat-faced parts (boards, module body) are exact."""
import re, sys
from collections import defaultdict

src = open(sys.argv[1], encoding="latin-1").read()
data = src[src.index("DATA;") + 5: src.rindex("ENDSEC;")]
ents = {}
for m in re.finditer(r"#(\d+)\s*=\s*(.*?);\s*(?=#\d+\s*=|$)", data, re.S):
    ents[int(m.group(1))] = m.group(2).replace("\n", "")

def typ(body):
    body = body.strip()
    if body.startswith("("):  # complex entity
        return set(re.findall(r"([A-Z_0-9]+)\s*\(", body))
    return {body[:body.index("(")].strip()}

def refs(body):
    return [int(x) for x in re.findall(r"#(\d+)", body)]

types = {i: typ(b) for i, b in ents.items()}
by_type = defaultdict(list)
for i, t in types.items():
    for tt in t:
        by_type[tt].append(i)

def nums(body):
    inner = body[body.index("(") + 1: body.rindex(")")]
    return inner

def point(i):
    b = ents[i]
    v = re.search(r"\(\s*'[^']*'\s*,\s*\(([^)]*)\)", b).group(1)
    return [float(x) for x in v.split(",")]

def direction(i):
    return point(i)

import math
def axis(i):
    # AXIS2_PLACEMENT_3D('',#loc,#axis,#refdir)
    r = refs(ents[i])
    o = point(r[0])
    z = direction(r[1]) if len(r) > 1 else [0, 0, 1]
    x = direction(r[2]) if len(r) > 2 else [1, 0, 0]
    def norm(v):
        n = math.sqrt(sum(c * c for c in v)); return [c / n for c in v]
    z = norm(z); x = norm(x)
    # make x orthogonal to z
    d = sum(a * b for a, b in zip(x, z)); x = norm([a - d * b for a, b in zip(x, z)])
    y = [z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]]
    return [[x[0], y[0], z[0], o[0]], [x[1], y[1], z[1], o[1]], [x[2], y[2], z[2], o[2]], [0, 0, 0, 1]]

def mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]

def inv(m):
    r = [[m[j][i] for j in range(3)] for i in range(3)]
    t = [-sum(r[i][k] * m[k][3] for k in range(3)) for i in range(3)]
    return [r[0] + [t[0]], r[1] + [t[1]], r[2] + [t[2]], [0, 0, 0, 1]]

def apply(m, p):
    return [m[i][0] * p[0] + m[i][1] * p[1] + m[i][2] * p[2] + m[i][3] for i in range(3)]

I4 = [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]

# product name per product_definition
pd_name = {}
for i in by_type["PRODUCT_DEFINITION"]:
    r = refs(ents[i]); pdf = r[0]
    prod = refs(ents[pdf])[0]
    pd_name[i] = re.search(r"'([^']*)'", ents[prod]).group(1)

# product_definition -> shape representation
pds_of = {}
for i in by_type["PRODUCT_DEFINITION_SHAPE"]:
    r = refs(ents[i])
    if r: pds_of[i] = r[0]
pd_rep = {}
for i in by_type["SHAPE_DEFINITION_REPRESENTATION"]:
    a, b = refs(ents[i])[:2]
    target = pds_of.get(a)
    if target in pd_name:
        pd_rep[target] = b

# representation -> extra reps (geometry) via SHAPE_REPRESENTATION_RELATIONSHIP w/o transform
rep_links = defaultdict(list)
for i in by_type["SHAPE_REPRESENTATION_RELATIONSHIP"]:
    if "REPRESENTATION_RELATIONSHIP_WITH_TRANSFORMATION" in types[i]:
        continue
    r = refs(ents[i]); rep_links[r[0]].append(r[1]); rep_links[r[1]].append(r[0])

# assembly occurrences: parent pd -> [(child pd, transform)]
children = defaultdict(list)
cdsr_by_pds = {}
for i in by_type["CONTEXT_DEPENDENT_SHAPE_REPRESENTATION"]:
    rr, pds = refs(ents[i])[:2]
    cdsr_by_pds[pds] = rr
for i in by_type["NEXT_ASSEMBLY_USAGE_OCCURRENCE"]:
    r = refs(ents[i]); parent, child = r[0], r[1]
    pds = [p for p, tgt in pds_of.items() if tgt == i]
    T = I4
    if pds and pds[0] in cdsr_by_pds:
        rr = cdsr_by_pds[pds[0]]
        body = ents[rr]
        idt = [x for x in refs(body) if "ITEM_DEFINED_TRANSFORMATION" in types.get(x, ())][0]
        a1, a2 = refs(ents[idt])[:2]
        T = mul(axis(a2), inv(axis(a1)))
    children[parent].append((child, T))

pt_cache = {}
def collect(rep, seen):
    """All cartesian points reachable from the items of a representation."""
    pts, circles = [], []
    stack = list(refs(ents[rep]))
    # skip the representation context (last ref)
    stack = stack[:-1]
    for linked in rep_links.get(rep, []):
        if linked not in seen:
            seen.add(linked)
            p, c = collect(linked, seen); pts += p; circles += c
    visited = set()
    while stack:
        x = stack.pop()
        if x in visited or x not in ents: continue
        visited.add(x)
        t = types[x]
        if "CARTESIAN_POINT" in t:
            pts.append(point(x)); continue
        if "CIRCLE" in t:
            r = refs(ents[x]); rad = float(ents[x].rsplit(",", 1)[1].strip(" )"))
            circles.append((axis(r[0]), rad))
        if t & {"SHAPE_REPRESENTATION", "ADVANCED_BREP_SHAPE_REPRESENTATION", "PRODUCT_DEFINITION"}:
            continue
        stack.extend(refs(ents[x]))
    return pts, circles

results = []
def walk(pd, T, depth):
    name = pd_name.get(pd, "?")
    rep = pd_rep.get(pd)
    pts, circles = (collect(rep, {rep}) if rep else ([], []))
    if pts:
        w = [apply(T, p) for p in pts]
        lo = [min(p[i] for p in w) for i in range(3)]; hi = [max(p[i] for p in w) for i in range(3)]
    else:
        lo = hi = None
    wc = [(apply(mul(T, a), [0, 0, 0]), [mul(T, a)[i][2] for i in range(3)], r) for a, r in circles]
    results.append((depth, name, lo, hi, wc))
    for c, Tc in children.get(pd, []):
        walk(c, mul(T, Tc), depth + 1)

all_children = {c for v in children.values() for c, _ in v}
roots = [pd for pd in pd_name if pd not in all_children]
for r in roots:
    walk(r, I4, 0)

want = sys.argv[2:] if len(sys.argv) > 2 else None
for depth, name, lo, hi, wc in results:
    if want and not any(w.lower() in name.lower() for w in want):
        continue
    if lo:
        size = [h - l for h, l in zip(hi, lo)]
        print("  " * depth + f"{name}: min {[round(v,3) for v in lo]} max {[round(v,3) for v in hi]} size {[round(v,3) for v in size]}")
    else:
        print("  " * depth + f"{name}: (no own geometry)")
    if want and wc:
        seen = set()
        for c, ax, r in sorted(wc, key=lambda e: -e[2]):
            key = (round(r, 3), tuple(round(v, 2) for v in c))
            if key in seen: continue
            seen.add(key)
            print("      circle r=%.3f d=%.3f centre %s axis %s" % (r, 2 * r, [round(v, 3) for v in c], [round(v, 3) for v in ax]))
