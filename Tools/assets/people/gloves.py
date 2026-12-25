"""Gloves and a balaclava, made from the skin beneath them: rounded off, thickened, given pads, seams and wrinkles."""
import bpy
import bmesh
import numpy as np

import garment as g
import paint as c
import wear
from human import BONES, FINGERS, INDEX, SIDES, smooth, unit

# What is worked out for each point of the glove and then drawn into its texture.
FIELDS = ("x", "y", "z", "back", "joint", "wrist", "tip", "knuckle", "thumb")


def soften(points, faces, amount, rounds, shrink=False):
    """Moves each point towards its neighbours. amount is per point."""
    from scipy import sparse
    edges = np.unique(np.sort(np.concatenate([[(f[i], f[(i + 1) % len(f)]) for i in range(len(f))] for f in faces]), 1), axis=0)
    n = len(points)
    m = sparse.coo_matrix((np.ones(len(edges) * 2), (edges.ravel("F"), edges[:, ::-1].ravel("F"))), (n, n)).tocsr()
    m = sparse.diags(1 / np.maximum(np.asarray(m.sum(1)).ravel(), 1)) @ m
    p = points.copy()
    for i in range(rounds):
        step = m @ p - p
        # Taubin's two steps, so that fingers do not get thin.
        p += step * (amount * (.6 if shrink or i % 2 == 0 else -.5))[:, None]
    return p


def fields(human, side, p, w, normal):
    """See FIELDS. Lengths in cm."""
    hand = human.bind[side + "Hand"]
    out_of_back = 1 if side == "Left" else -1
    q = (p - hand[:3, 3]) @ hand[:3, :3]
    back = np.zeros(len(p))
    joint = np.full(len(p), 9.0)
    tip = np.zeros(len(p))
    total = w[:, INDEX[side + "Hand"]] + w[:, INDEX[side + "Forearm"]] + w[:, INDEX[side + "ForearmTwist"]]
    back += normal @ hand[:3, 1] * out_of_back * total
    for finger in FINGERS:
        for i in (1, 2, 3):
            b = f"{side}{finger}{i}"
            share = w[:, INDEX[b]]
            m = human.bind[b]
            back += normal @ m[:3, 1] * out_of_back * share
            total += share
            if i > 1:
                near = share + w[:, INDEX[f"{side}{finger}{i - 1}"]] > .6
                z = (p - m[:3, 3]) @ m[:3, 2]
                joint = np.where(near & (np.abs(z) < np.abs(joint)), z, joint)
            if i == 3:
                tip = np.maximum(tip, share)
    knuckle = np.full(len(p), 9.0)
    for finger in FINGERS[1:]:
        knuckle = np.minimum(knuckle, np.linalg.norm((p - human.bind[f"{side}{finger}1"][:3, 3]) @ human.bind[f"{side}{finger}1"][:3, :3] * [1.0, .35, 1.0], axis=1))
    thumb = sum(w[:, INDEX[f"{side}Thumb{i}"]] for i in (1, 2, 3))
    return np.stack([q[:, 0], q[:, 1] * out_of_back, q[:, 2], back / np.maximum(total, 1e-6), joint, q[:, 2], tip, knuckle, thumb], 1)


def gloves(human, triangles, reach=5.0):
    """Returns the dense mesh with its fields, and the light Part."""
    share = wear.arm_share(human.weights, "Left") + wear.arm_share(human.weights, "Right")
    along = np.where(human.rest[:, 1] > 0, wear.local(human, "LeftForearm", human.rest)[:, 2], wear.local(human, "RightForearm", human.rest)[:, 2])
    keep = np.zeros(len(share), bool)
    keep[sorted(human.body.groups["body"])] = True
    part = wear.skin_part(human, "gloves", keep & (share > .5) & (along < reach))
    # The arm has its own place in the texture, far from the hand's.
    chosen = [i for i, t in enumerate(part.face_uvs) if (part.uvs[t][:, 1] < .21).all()]
    part.faces, part.face_uvs = [part.faces[i] for i in chosen], [part.face_uvs[i] for i in chosen]
    part = wear.tidy(part)
    # The nails go, and the hand gets a little stronger.
    end = sum(part.weights[:, INDEX[f"{s}{f}3"]] for s in SIDES for f in FINGERS)
    part.points = soften(part.points, part.faces, .25 + .75 * smooth(end * 1.6), 16)
    ob = wear.to_object(part)
    g.apply(ob, "SUBSURF", levels=1, render_levels=1)
    p, n, w = g.points_of(ob), g.normals_of(ob), g.read_weights(ob, len(BONES))
    f = np.where((p[:, 1] > 0)[:, None], fields(human, "Left", p, w, n), fields(human, "Right", p, w, n))
    back = smooth(f[:, 3] * 1.5 + .5)
    grow = .09 + .08 * back
    # Moulded pads over the knuckles, a strap around the wrist, the loose end of the cuff.
    pad = smooth((1.2 - f[:, 7]) / .4) * smooth((f[:, 3] - .25) / .3)
    grow += .26 * pad
    strap = smooth((f[:, 5] + 2.0) / .25) * smooth((.7 - f[:, 5]) / .25)
    grow += .13 * strap + .12 * smooth((f[:, 5] - .8) / 2)
    # Cloth gathers where a finger bends.
    grow += .035 * np.cos(np.clip(f[:, 4], -.9, .9) * np.pi / .3) * smooth((.9 - np.abs(f[:, 4])) / .3) * smooth(.8 - f[:, 3])
    p = p + n * grow[:, None]
    ob.data.vertices.foreach_set("co", (p / 100).astype(np.float32).ravel())
    ob.data.update()
    dense = ob
    light = dense.copy()
    light.data = dense.data.copy()
    bpy.context.scene.collection.objects.link(light)
    wear.decimate(light, triangles)
    f[:, 0:3] = p  # places in space, for noise and fabric
    return dense, light, f


def drawn(ob, values, size):
    """Values per point of a mesh, drawn into its texture."""
    ob.data.calc_loop_triangles()
    tris = np.empty(len(ob.data.loop_triangles) * 3, np.int32)
    ob.data.loop_triangles.foreach_get("loops", tris)
    uv = np.empty(len(ob.data.loops) * 2, np.float32)
    ob.data.uv_layers[0].data.foreach_get("uv", uv)
    vertex = np.empty(len(ob.data.loops), np.int32)
    ob.data.loops.foreach_get("vertex_index", vertex)
    return c.raster(uv.reshape(-1, 2), tris.reshape(-1, 3), values[vertex], size)


def line(d, width):
    return np.exp(-(d / width) ** 2)


def paint_gloves(f, mask, per_cm, fabric, leather, colours):
    """f: the drawn fields. fabric and leather: (colour, normal, roughness) tiled to the same size.
    colours: back, palm, pads, strap, linear. Returns colour, normal vectors to add, roughness, shade."""
    p, back, joint, wrist, tip, knuckle, thumb = f[..., :3], f[..., 3], f[..., 4], f[..., 5], f[..., 6], f[..., 7], f[..., 8]
    inner = smooth((.12 - back) / .06)      # leather on the inside of the hand
    pad = smooth((1.14 - knuckle) / .08) * smooth((back - .3) / .1)
    strap = smooth((wrist + 1.95) / .06) * smooth((.65 - wrist) / .06)
    cap = smooth((tip - .93) / .04) * smooth((back - .05) / .06) * 0
    base = np.zeros(back.shape + (3,), np.float32)
    lay = lambda below, colour, amount: below * (1 - amount[..., None]) + np.asarray(colour, np.float32) * amount[..., None]
    base = lay(base + np.float32(colours[0]), colours[1], np.maximum(inner, cap))
    base = lay(lay(base, colours[2], pad), colours[3], strap)
    detail = fabric[0] / fabric[0].mean((0, 1))
    grain = leather[0] / leather[0].mean((0, 1))
    cloth = 1 - np.maximum(np.maximum(inner, pad), 0)
    base = base * (1 + (detail - 1) * (1.3 * cloth[..., None])) * (1 + (grain - 1) * (.5 * inner[..., None]))
    # Seams: where leather meets cloth, and once along the middle of the palm.
    seam = line(back - .12, .035) * (1 - pad) * (1 - strap)
    stitch = seam * (np.sin((p @ np.float32([1, .6, 1.3])) * 2 * np.pi / .32) > -.2)
    height = -.028 * line(back - .12, .05) * (1 - strap) + .022 * stitch
    # Wrinkles across the joints: sharp on the inside, soft on the back.
    n1, n2 = c.clouds(p, 1.4, 3) - .5, c.clouds(p, 5.0, 9) - .5
    bend = joint + n1 * .35
    height += inner * -.05 * (line(bend, .06) + .6 * line(bend - .33, .05) + .5 * line(bend + .3, .05))
    height += (1 - inner) * .02 * np.cos(np.clip(bend, -1, 1) * np.pi / .26) * line(joint, .6)
    height += .06 * n1 * (1 - pad) + .03 * (c.clouds(p, .5, 21) - .5) * inner
    height += .05 * smooth((1.14 - knuckle) / .1) * smooth((back - .3) / .1)
    for r in (.8,):
        height -= .03 * line(knuckle - r, .035) * pad
    edge = np.maximum(line(wrist + 1.95, .05), line(wrist - .65, .05))
    height += .05 * strap - .03 * edge + .012 * strap * np.sin(wrist * 2 * np.pi / .22)
    # What goes on into the sleeve is plain cloth, because its texture is the last row of texels here.
    plain = smooth((wrist - .68) / .1)
    height *= 1 - plain
    height[~mask] = 0
    n = c.normal_from(height, per_cm)
    n = c.blend_normals(n, fabric[1], 1.3 * (cloth * (1 - plain))[..., None])
    n = c.blend_normals(n, leather[1], .5 * (inner * (1 - plain))[..., None])
    rough = .88 * cloth + .62 * inner + .5 * pad
    # Handled: dark and shiny where the hand grips, pale on the edges.
    grip = smooth((.1 - back) / .3) * smooth(.75 + n2 * 1.2)
    rough = rough - .14 * grip * inner + n1 * .12
    base = base * (1 - .28 * grip * inner + .5 * n2 + .25 * n1)[..., None]
    base = base * (1 - .45 * seam + .55 * stitch)[..., None]
    base = base + np.float32([.03, .026, .02]) * (smooth((c.clouds(p, 2.2, 33) - .55) / .3) * (1 - strap))[..., None]
    base *= (1 - .35 * edge)[..., None]
    base = lay(base, np.float32(colours[3]) * .55, plain)
    rough = rough * (1 - plain) + .92 * plain
    shade = 1 - .45 * line(joint, .16) * inner - .3 * edge - .25 * seam
    return np.clip(base, .004, 1), n, np.clip(rough, .3, 1), shade


def into_sleeve(human, part, deep=4.5, narrow=.62):
    """The cuff goes on into the sleeve and gets narrower there, around its own middle: the bones run nearer to one side of
    the wrist, and a cuff that is narrowed around them comes out through the sleeve on the other."""
    rim = part.points[wear.open_points(part)]
    middle = {sign: rim[rim[:, 1] * sign > 0].mean(0) for sign in (1, -1)}

    def way(p):
        sign = 1 if p[1] > 0 else -1
        along = human.bind[("Left" if sign > 0 else "Right") + "Forearm"][:3, 2]
        out = p - middle[sign]
        return (out - along * (out @ along)) * (narrow - 1) + along * deep
    return wear.add_lips(part, way, 0, 1.0, True)


def balaclava(human, triangles):
    """The head under its mask: no lips, no lids, just what cloth shows of them."""
    b = human.body
    uv = b.uvs
    head = np.zeros(len(human.rest), bool)
    head[sorted(b.groups["body"])] = True
    head &= (human.rest[:, 2] > 146.5) & (np.abs(human.rest[:, 1]) < 12)
    # Mouth and nostrils inside have their own places in the texture.
    chosen = [i for i, f in enumerate(b.faces) if all(head[v] for v in f) and uv[b.face_uvs[i]].mean(0)[0] > .625 and .13 < uv[b.face_uvs[i]].mean(0)[1] < .84]
    part = wear.tidy(wear.Part("balaclava", human.rest.copy(), [b.faces[i] for i in chosen], uv, [b.face_uvs[i] for i in chosen], human.weights.copy()))
    ob = wear.to_object(part)
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    layer = bm.loops.layers.uv.active
    rim = [e for e in bm.edges if e.is_boundary and all(v.co.z > 1.555 and v.co.x > .03 for v in e.verts)]
    new = bmesh.ops.holes_fill(bm, edges=rim, sides=0)["faces"]
    for f in new:
        for l in f.loops:
            other = [o for o in l.vert.link_loops if o.face not in new]
            if other:
                l[layer].uv = other[0][layer].uv
    bmesh.ops.triangulate(bm, faces=new)
    bm.to_mesh(ob.data)
    bm.free()
    part = wear.to_part(ob, "balaclava")
    bpy.data.objects.remove(ob)
    p = part.points
    ear = smooth((np.abs(p[:, 1]) - 6.6) / .8) * smooth((p[:, 2] - 157) / 2) * smooth((5 - p[:, 0]) / 2)
    lips = np.exp(-((p[:, 2] - 158.8) / 2.6) ** 2) * (p[:, 0] > 5)
    eyes = np.exp(-((p[:, 2] - 166) / 2.6) ** 2) * (p[:, 0] > 4)
    p = soften(p, part.faces, np.clip(.35 + ear + lips + eyes, 0, 1), 24)
    # Cloth is stretched over the lips and does not follow them.
    part.points = soften(p, part.faces, np.clip(lips * 1.6, 0, 1), 60, shrink=True)
    ob = wear.to_object(part)
    n = g.normals_of(ob)
    p = part.points + n * .38
    p[:, 1] = np.sign(p[:, 1]) * np.minimum(np.abs(p[:, 1]), 8.0)
    ob.data.vertices.foreach_set("co", (p / 100).astype(np.float32).ravel())
    g.apply(ob, "SUBSURF", levels=1, render_levels=1)
    p, n = g.points_of(ob), g.normals_of(ob)
    # Cloth pulls from the nose to the ears and gathers around the neck.
    around = np.arctan2(p[:, 1], p[:, 0] - 1)
    pull = .09 * np.sin((p[:, 2] - 158) * 2.1 - np.abs(around) * 5) * smooth((np.abs(around) - .4) / .5) * smooth((165 - p[:, 2]) / 3) * smooth((p[:, 2] - 153) / 3)
    gather = .22 * np.sin((p[:, 2] - .9 * np.cos(around * 2 + 1)) * 3.0 + 1.2 * np.sin(around * 3)) * smooth((156 - p[:, 2]) / 3)
    p = p + n * (pull + gather)[:, None]
    ob.data.vertices.foreach_set("co", (p / 100).astype(np.float32).ravel())
    ob.data.update()
    light = ob.copy()
    light.data = ob.data.copy()
    bpy.context.scene.collection.objects.link(light)
    # What the helmet hides is not needed.
    wear.slice_off(light, [0, 0, 170.8], [0, 0, 1])
    wear.decimate(light, triangles)
    return ob, light, p


def neck(part):
    """The mask goes on down into the collar."""
    def way(p):
        # Wide enough to stand clear of the shirt until it goes in where the shoulders begin.
        reach = p[:2] - [-1.6, 0]
        inside = reach * min(1.07, 6.9 / np.linalg.norm(reach)) + [-1.9, 0]
        return np.array([*(inside - p[:2]), 144 - p[2]]) if p[2] < 168 else np.array([0, 0, .1])
    return wear.add_lips(part, way, .1, 1.0, True)
