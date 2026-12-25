"""What people wear and are: every function gives a Part in the bind pose, and where there is one the dense mesh behind it."""
import dataclasses

import bpy  # before bmesh, which only exists once it is loaded
import bmesh
import numpy as np

import garment as g
from human import BONES, FINGERS, INDEX, SIDES, deform, four, read_obj, smooth


@dataclasses.dataclass
class Part:
    name: str
    points: np.ndarray      # bind pose, work frame, cm
    faces: list
    uvs: np.ndarray
    face_uvs: list
    weights: np.ndarray

    @property
    def triangles(self):
        return sum(len(f) - 2 for f in self.faces)


def to_object(part, points=None, name=None):
    ob = g.new_object(name or part.name, part.points if points is None else points, part.faces, part.uvs, part.face_uvs)
    g.store_weights(ob, part.weights)
    return ob


def to_part(ob, name):
    mesh = ob.data
    uv = np.empty(len(mesh.loops) * 2, np.float32)
    mesh.uv_layers[0].data.foreach_get("uv", uv)
    faces = [list(p.vertices) for p in mesh.polygons]
    loops = [list(p.loop_indices) for p in mesh.polygons]
    # Corners that share point and place in the texture become one again.
    vertex = np.empty(len(mesh.loops), int)
    mesh.loops.foreach_get("vertex_index", vertex)
    rows = np.round(np.concatenate([vertex[:, None], uv.reshape(-1, 2) * 16384], 1)).astype(int)
    _, first, same = np.unique(rows, axis=0, return_index=True, return_inverse=True)
    same = same.ravel()
    return Part(name, g.points_of(ob), faces, uv.reshape(-1, 2)[first].astype(float), [same[l] for l in loops], four(g.read_weights(ob, len(BONES))))


def decimate(ob, triangles):
    now = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    if now > triangles:
        g.apply(ob, "DECIMATE", decimate_type="COLLAPSE", ratio=triangles / now, use_collapse_triangulate=True)
    return ob


def reduce(part, triangles):
    ob = decimate(to_object(part), triangles)
    out = to_part(ob, part.name)
    bpy.data.objects.remove(ob)
    return out


def item(human, mhclo, obj, name, keep=None):
    """A MakeHuman garment, fitted and carried into the bind pose."""
    raw, weights = human.body.fit(mhclo)
    _, uvs, faces, face_uvs = read_obj(obj)
    points = human.place(raw, weights)
    part = Part(name, points, faces, uvs, face_uvs, human.skin(points, weights))
    if keep is not None:
        chosen = [i for i, f in enumerate(faces) if keep(points[f].mean(0))]
        part.faces, part.face_uvs = [faces[i] for i in chosen], [face_uvs[i] for i in chosen]
    return tidy(part)


def tidy(part):
    old = np.unique(np.concatenate([np.ravel(f) for f in part.faces]))
    number = np.zeros(len(part.points), int)
    number[old] = np.arange(len(old))
    part.points, part.weights = part.points[old], part.weights[old]
    part.faces = [number[np.array(f)].tolist() for f in part.faces]
    return part


def arm_share(weights, side):
    names = [side + n for n in ("UpperArm", "UpperArmTwist", "Elbow", "Forearm", "ForearmTwist", "Hand")]
    names += [f"{side}{f}{i}" for f in FINGERS for i in (1, 2, 3)]
    return weights[:, [INDEX[n] for n in names]].sum(1)


def local(human, bone, points):
    m = human.bind[bone]
    return (points - m[:3, 3]) @ m[:3, :3]


def slice_off(ob, point, normal, where=None):
    """Cuts the mesh straight and drops what lies on the normal's side. where limits the cut to some faces."""
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    chosen = [f for f in bm.faces if where is None or where(np.array(f.calc_center_median()) * 100)]
    geometry = list({v for f in chosen for v in f.verts}) + list({e for f in chosen for e in f.edges}) + chosen
    bmesh.ops.bisect_plane(bm, geom=geometry, plane_co=np.asarray(point) / 100, plane_no=normal, clear_outer=True)
    loose = [v for v in bm.verts if not v.link_faces]
    bmesh.ops.delete(bm, geom=loose, context="VERTS")
    bm.to_mesh(ob.data)
    bm.free()
    ob.data.update()


def boundary(ob):
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    out = np.array([v.is_boundary for v in bm.verts])
    bm.free()
    return out


def add_lips(part, inwards, thick=.25, deep=2.5, plain=False):
    """Folds every open edge back into the garment, so that nobody looks through the cloth. inwards gives the way for a point."""
    pairs, normal = {}, vertex_normals(part)
    for f, t in zip(part.faces, part.face_uvs):
        for i in range(len(f)):
            j = (i + 1) % len(f)
            pairs[f[i], f[j]] = (t[i], t[j])
    open_edges = [(e, t) for e, t in pairs.items() if (e[1], e[0]) not in pairs]
    ring = sorted({v for e, _ in open_edges for v in e})
    first = {v: len(part.points) + i for i, v in enumerate(ring)}
    second = {v: len(part.points) + len(ring) + i for i, v in enumerate(ring)}
    p, n = part.points[ring], normal[ring]
    way = np.array([inwards(q) for q in p])
    part.points = np.concatenate([part.points, p - n * thick, p + way * deep - n * (thick + .1)])
    part.weights = np.concatenate([part.weights] + [part.weights[ring]] * 2)
    if plain:
        # One small spot of the texture for all of it, where the edge's own row of texels would be drawn out to stripes.
        at = np.array(sorted({i for _, t in open_edges for i in t}))
        spot = part.uvs[at[len(at) // 2]]
        fresh = {i: len(part.uvs) + k for k, i in enumerate(at)}
        part.uvs = np.concatenate([part.uvs, spot + (part.uvs[at] - spot) * .01])
        open_edges = [(e, (fresh[a], fresh[b])) for e, (a, b) in open_edges]
    for (a, b), (ta, tb) in open_edges:
        part.faces += [[b, a, first[a], first[b]], [first[b], first[a], second[a], second[b]]]
        part.face_uvs += [[tb, ta, ta, tb]] * 2
    return part


def open_points(part):
    count = {}
    for f in part.faces:
        for i, j in zip(f, list(f[1:]) + [f[0]]):
            e = min(i, j), max(i, j)
            count[e] = count.get(e, 0) + 1
    return sorted({i for e, n in count.items() if n == 1 for i in e})


def unit(v):
    return v / max(np.linalg.norm(v), 1e-9)


def vertex_normals(part):
    n = np.zeros_like(part.points)
    for f in part.faces:
        p = part.points[f]
        for i in range(1, len(f) - 1):
            n[f] += np.cross(p[i] - p[0], p[i + 1] - p[0])
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)


def remember(ob, points):
    for k in range(3):
        a = ob.data.attributes.new(f"rest{k}", "FLOAT", "POINT")
        a.data.foreach_set("value", points[:, k].astype(np.float32))


def remembered(ob):
    out = np.empty((3, len(ob.data.vertices)), np.float32)
    for k in range(3):
        ob.data.attributes[f"rest{k}"].data.foreach_get("value", out[k])
    return out.T.astype(float)


def skin_part(human, name, keep, uvs=True):
    """Some of the bare body, with MakeHuman's own places in the texture."""
    b = human.body
    points = human.rest
    chosen = [i for i, f in enumerate(b.faces) if all(keep[v] for v in f)]
    return tidy(Part(name, points.copy(), [b.faces[i] for i in chosen], b.uvs, [b.face_uvs[i] for i in chosen], human.weights.copy()))


def sleeves(human, now, triangles, torso=False, level=2, frames=55, cuff=4.6, loose=1.5, extra=.08):
    """Two shirt sleeves, or with torso the whole shirt. Returns the dense mesh in the pose and the light Part."""
    points, weights = human.rest, human.weights
    left, right = arm_share(weights, "Left"), arm_share(weights, "Right")
    body = np.zeros(len(points), bool)
    body[sorted(human.body.groups["body"])] = True
    keep = body & (points[:, 2] < 156) & (weights[:, INDEX["Head"]] < .5)
    if torso:
        keep &= (points[:, 2] > 88) | (left + right > .5)
    else:
        keep &= left + right > .02
    for side, share in (("Left", left), ("Right", right)):
        keep &= ~((share > .5) & (local(human, side + "Forearm", points)[:, 2] < -3))
    p, faces, old = g.cut(points, human.body.faces, keep)
    ob = g.new_object("shirt", p, faces)
    g.store_weights(ob, weights[old])
    # Straight edges at wrist, neck and hem, where the body's own mesh would leave steps.
    for side, sign in (("Left", 1), ("Right", -1)):
        m = human.bind[side + "Forearm"]
        slice_off(ob, m[:3, 3] + m[:3, 2] * 1.2, -m[:3, 2], lambda c, m=m, s=sign: c[1] * s > 30 and (c - m[:3, 3]) @ m[:3, 2] < 9)
        if not torso:
            slice_off(ob, [0, 14.5 * sign, 0], [0, -sign, 0], lambda c, s=sign: -1 < c[1] * s < 25)
    if torso:
        slice_off(ob, [0, 0, 91], [0, 0, -1], lambda c: abs(c[1]) < 24 and c[2] < 100)
        slice_off(ob, [0, 0, 151.5], [-.35, 0, 1], lambda c: c[2] > 140 and abs(c[1]) < 12)
    p = g.points_of(ob)
    w = g.read_weights(ob, len(BONES))
    normal = g.normals_of(ob)
    arms = arm_share(w, "Left") + arm_share(w, "Right")
    side_of = np.where(p[:, 1] > 0, 0, 1)
    along = np.where(side_of == 0, local(human, "LeftForearm", p)[:, 2], local(human, "RightForearm", p)[:, 2])
    grow = .55 + (loose - .55) * arms * smooth((along - cuff + .5) / 4)
    ob.data.vertices.foreach_set("co", ((p + normal * grow[:, None]) / 100).astype(np.float32).ravel())
    # Sewn under the arm, around the shoulder and down the sides.
    arm_frame = [local(human, s + "UpperArm", p) for s in SIDES]
    fore_frame = [local(human, s + "Forearm", p) for s in SIDES]
    label = np.zeros(len(ob.data.polygons), int)
    for i, f in enumerate(ob.data.polygons):
        v = list(f.vertices)
        s = side_of[v[0]]
        if arms[v].mean() > .5 or not torso:
            q = arm_frame[s][v].mean(0)
            q = q if q[2] > 0 else fore_frame[s][v].mean(0)
            label[i] = 10 * (s + 1) + (q[1] > 0) + 2 * (q[0] > 0)
        else:
            label[i] = 1 if normal[v].mean(0)[0] > 0 else 2
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bm.faces.ensure_lookup_table()
    for e in bm.edges:
        if len(e.link_faces) == 2:
            a, b = (label[f.index] for f in e.link_faces)
            if a >= 10 and b >= 10:
                e.seam = bool(a // 10 == b // 10 and {a % 10, b % 10} == {0, 1})
            else:
                e.seam = bool(a != b)
    bm.to_mesh(ob.data)
    bm.free()
    g.select_only(ob)
    ob.data.uv_layers.new(name="UV")
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.unwrap(method="ANGLE_BASED", margin=.01)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(margin=.008, rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    # First the big folds on a coarse cloth, then small ones on a dense one.
    skin = deform(human.rest, human.weights, now, human.bones)
    rest = ob
    for step in range(level):
        rest.name = "rest"
        g.apply(rest, "SUBSURF", levels=1, render_levels=1)
        p = g.points_of(rest)
        w = four(g.read_weights(rest, len(BONES)))
        if step == 0:
            start = deform(p, w, now, human.bones)
        else:
            g.apply(ob, "SUBSURF", levels=1, render_levels=1)
            start = g.points_of(ob)
            bpy.data.objects.remove(ob)
        ob = rest.copy()
        ob.data = rest.data.copy()
        bpy.context.scene.collection.objects.link(ob)
        ob.data.vertices.foreach_set("co", (start / 100).astype(np.float32).ravel())
        ob.data.update()
        edge = boundary(ob)
        along = np.where(p[:, 1] > 0, local(human, "LeftForearm", p)[:, 2], local(human, "RightForearm", p)[:, 2])
        arms = np.abs(p[:, 1]) > 27
        pins = np.where(edge, 1.0, np.where(arms & (along < cuff), .35, 0.0))
        # Dense cloth keeps the big folds where they are.
        g.fall(ob, p, [(skin, human.body.faces)], pins if step == 0 else np.maximum(pins, .03), frames=frames if step == 0 else frames // 4,
               shrink=-extra, bend=.35 if step == 0 else .05, self_collision=step == 0)
    bpy.data.objects.remove(rest)
    remember(ob, p)
    # The cuff is two layers and ends in a seam.
    n = g.normals_of(ob)
    lift = np.where(arms, .16 * smooth((cuff + .25 - along) / .3), 0)
    ob.data.vertices.foreach_set("co", ((g.points_of(ob) + n * lift[:, None]) / 100).astype(np.float32).ravel())
    ob.data.update()
    dense = ob
    light = dense.copy()
    light.data = dense.data.copy()
    bpy.context.scene.collection.objects.link(light)
    g.apply(light, "SMOOTH", factor=.5, iterations=3)
    decimate(light, triangles)
    g.apply(dense, "SUBSURF", levels=1, render_levels=1)
    return dense, light


def finish(human, light, now, name, most=3.0):
    """From the pose back to the bind pose: what the cloth moved away from the skin is turned back with the limb. Undoing
    the whole skinning would tear it where an elbow is bent so far that the bones nearly cancel each other out."""
    rest = remembered(light)
    part = to_part(light, name)
    m = np.einsum("nb,bij->nij", part.weights, np.stack([now[b] @ np.linalg.inv(human.bones[b]) for b in range(len(BONES))]))[:, :3, :3]
    u, _, v = np.linalg.svd(m)
    turn = u @ v
    moved = part.points - deform(rest, part.weights, now, human.bones)
    size = np.linalg.norm(moved, axis=1, keepdims=True)
    moved *= np.minimum(1, most / np.maximum(size, 1e-9))
    part.points = rest + np.einsum("nji,nj->ni", turn, moved)
    cuffs = [human.bind[s + "Forearm"][:3, 2] for s in SIDES]
    wrists = [np.mean([p for p in part.points[open_points(part)] if p[1] * sign > 30], 0) for sign in (1, -1)]

    def way(p):
        if abs(p[1]) > 30:
            # Short and inwards: a dent in the cuff must not reach the folded edge, or it shows on the outside.
            side = 0 if p[1] > 0 else 1
            out = p - wrists[side]
            return cuffs[side] * .5 - unit(out - cuffs[side] * (out @ cuffs[side])) * .2
        if abs(p[1]) > 13 and p[2] > 115:
            return np.array([0, np.sign(p[1]), 0])
        return np.array([0, 0, -1.0 if p[2] > 125 else 1.0])
    return add_lips(part, way)


def snug(points, zones, legs=.35, trunk=.35, room=1.4, arms=0.0):
    """Clothes stay close to what can be hit: what stands further off than room is pulled in to a share of that. Legs all
    around, the trunk to the sides and less to the front and back, where a shot that seems to hit a pouch hits what is behind."""
    p = points.copy()
    leg = [z for z in zones if z[7] in (7, 8)]
    low = 1 - smooth((p[:, 2] - 80) / 16)
    for side in (1, -1):
        mine = p[:, 1] * side >= 0
        best, way = np.full(len(p), 1e9), np.zeros_like(p)
        for z in leg:
            if z[1] * side < 0:
                continue
            a, b = z[:3], z[3:6]
            t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
            d = p - a - t[:, None] * (b - a)
            r = np.linalg.norm(d, axis=1)
            closer = r - z[6] < best
            best = np.where(closer, r - z[6], best)
            way = np.where(closer[:, None], d / np.maximum(r, 1e-9)[:, None], way)
        too = np.where(mine, np.maximum(best - room, 0), 0) * (1 - legs) * low * smooth((p[:, 2] - 9) / 10)
        p -= way * [1, 1, 0] * too[:, None]
    height = [0, 92, 98, 105, 112, 120, 127, 133, 139, 146]
    wide = np.interp(p[:, 2], height, [18, 18, 19, 18, 17.6, 18.5, 20, 20.3, 20.5, 20.5]) + room - 1
    high = 1 - low
    y = np.abs(p[:, 1])
    p[:, 1] -= np.sign(p[:, 1]) * np.maximum(y - wide, 0) * (1 - trunk) * high * (1 - smooth((p[:, 2] - 134) / 8))
    deep = np.interp(p[:, 2], height, [10, 11, 12, 11.6, 11.5, 11.7, 12, 11, 10, 9]) + 2
    x = np.abs(p[:, 0])
    p[:, 0] -= np.sign(p[:, 0]) * np.maximum(x - deep, 0) * .4 * high
    # Arms hang free here and are somewhere else in the game.
    return points + (p - points) * (1 - np.clip(np.asarray(arms, float) * 1.5, 0, 1)).reshape(-1, 1)
