import math
import os
import random

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector, noise
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
REPO = os.path.dirname(ROOT)
GROUND_BLEND = os.path.join(ROOT, "models", "hillKnoll", "model.blend")
GROUND_IMAGE = os.path.join(REPO, "assets", "models", "hillKnoll", "textures", "hillKnollGroundB_color.png")
TEXTURES = os.path.join(REPO, "assets", "models", "hillPath", "textures")
SHAPE = "c"
SLABS = "hillPathSlabsC"
DIRT = "hillPathDirtC"
SEED = 7

STONE_LIGHT, STONE_COOL, STONE_WARM, STONE_SIDE = 0, 1, 2, 3
MOSS_BRIGHT, MOSS_MID, MOSS_DEEP, LICHEN = 4, 5, 6, 7
CELLS = [
    (0.69, 0.67, 0.61),
    (0.59, 0.61, 0.62),
    (0.65, 0.61, 0.54),
    (0.40, 0.43, 0.47),
    (0.62, 0.70, 0.30),
    (0.45, 0.57, 0.24),
    (0.28, 0.42, 0.21),
    (0.76, 0.76, 0.54),
]


class Ground:
    def __init__(self):
        with bpy.data.libraries.load(GROUND_BLEND, link=True, relative=False) as (src, dst):
            dst.meshes = ["a_ground"]
        mesh = dst.meshes[0]
        self.library = mesh.library
        self.points = [v.co.copy() for v in mesh.vertices]
        self.polygons = [list(p.vertices) for p in mesh.polygons]
        layer = mesh.uv_layers.active.data
        self.uvs = [sum((layer[i].uv for i in p.loop_indices), Vector((0, 0))) / p.loop_total for p in mesh.polygons]
        self.tree = BVHTree.FromPolygons(self.points, self.polygons)
        image = bpy.data.images.load(GROUND_IMAGE)
        w, h = image.size
        self.image = np.array(image.pixels[:]).reshape(h, w, 4)[:, :, :3]
        bpy.data.images.remove(image)

    def hit(self, x, y):
        location, normal, index, _ = self.tree.ray_cast(Vector((x, y, 200.0)), Vector((0, 0, -1)))
        return location, index

    def height(self, x, y):
        return self.hit(x, y)[0].z

    def colour(self, x, y):
        uv = self.uvs[self.hit(x, y)[1]]
        h, w, _ = self.image.shape
        return self.image[min(h - 1, int(uv.y * h)), min(w - 1, int(uv.x * w))]

    def release(self):
        bpy.data.libraries.remove(self.library)


def islands(mesh):
    bm = bmesh.new()
    bm.from_mesh(mesh)
    seen, centres = set(), []
    for start in bm.verts:
        if start.index in seen:
            continue
        stack, members = [start], []
        seen.add(start.index)
        while stack:
            v = stack.pop()
            members.append(v.co.copy())
            for e in v.link_edges:
                o = e.other_vert(v)
                if o.index not in seen:
                    seen.add(o.index)
                    stack.append(o)
        centres.append(sum(members, Vector()) / len(members))
    bm.free()
    return centres


def chain(points):
    return sorted((p.to_2d() for p in points), key=lambda p: p.y)


def smooth(points, radius):
    out = []
    for i in range(len(points)):
        window = points[max(0, i - radius):i + radius + 1]
        out.append(sum(window, Vector((0, 0))) / len(window))
    out[0], out[-1] = points[0], points[-1]
    return out


def resample(points, step):
    lengths = [0.0]
    for a, b in zip(points, points[1:]):
        lengths.append(lengths[-1] + (b - a).length)
    total = lengths[-1]
    count = int(total / step) + 1
    out, j = [], 0
    for k in range(count + 1):
        s = min(total, k * total / count)
        while j < len(lengths) - 2 and lengths[j + 1] < s:
            j += 1
        t = (s - lengths[j]) / max(1e-6, lengths[j + 1] - lengths[j])
        out.append(points[j].lerp(points[j + 1], t))
    return out, total


class Route:
    def __init__(self, base):
        raw, self.length = resample(smooth(smooth(chain(islands(base)), 4), 4), 0.3)
        self.count = len(raw)
        self.step = self.length / (self.count - 1)
        self.centre, self.side, self.width = [], [], []
        for i, p in enumerate(raw):
            s = i * self.step
            tangent = (raw[min(i + 1, self.count - 1)] - raw[max(i - 1, 0)]).normalized()
            side = Vector((-tangent.y, tangent.x))
            taper = min(1.0, s / 2.5, (self.length - s) / 2.5)
            offset = 0.28 * noise.noise(Vector((s * 0.13, 3.1, 0.4))) * taper
            width = 1.35 + 0.45 * noise.noise(Vector((s * 0.21, 7.7, 1.3)))
            width += 0.6 * max(0.0, 1.0 - (self.length - s) / 3.0)
            self.centre.append(p + side * offset)
            self.side.append(side)
            self.width.append(width)

    def at(self, s):
        f = max(0.0, min(self.count - 1.0, s / self.step))
        i = min(int(f), self.count - 2)
        t = f - i
        return (self.centre[i].lerp(self.centre[i + 1], t),
                self.side[i].lerp(self.side[i + 1], t).normalized(),
                self.width[i] * (1 - t) + self.width[i + 1] * t)

    def sink(self, s):
        return -0.08 * max(0.0, 1.0 - s / 1.2, 1.0 - (self.length - s) / 1.0)


def cell_uv(cell, rng):
    u = (cell + 0.5 + rng.uniform(-0.2, 0.2)) / len(CELLS)
    return (u, rng.uniform(0.3, 0.7))


class Builder:
    def __init__(self, rng):
        self.rng = rng
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")

    def face(self, verts, cell, smooth=True, uvs=None):
        f = self.bm.faces.new(verts)
        f.smooth = smooth
        for k, loop in enumerate(f.loops):
            loop[self.uv].uv = uvs[k] if uvs else cell_uv(cell, self.rng)
        return f

    def mesh(self, name):
        old = bpy.data.meshes.get(name)
        if old:
            old.name = name + "_old"
        mesh = bpy.data.meshes.new(name)
        self.bm.normal_update()
        self.bm.to_mesh(mesh)
        self.bm.free()
        mesh.use_fake_user = True
        if old:
            old.user_remap(mesh)
            bpy.data.meshes.remove(old)
        return mesh


def build_dirt(route, ground):
    b = Builder(random.Random(SEED))
    fractions = [-1.0, -0.72, -0.36, 0.0, 0.36, 0.72, 1.0]
    rows = []
    for i in range(route.count):
        s = i * route.step
        centre, side, width = route.centre[i], route.side[i], route.width[i]
        row = []
        for f in fractions:
            reach = abs(f) * width / 2
            if abs(f) == 1.0:
                reach *= 1.0 + 0.32 * noise.noise(Vector((s * 0.9, f * 5.0, 1.7)))
            elif abs(f) > 0.5:
                reach *= 1.0 + 0.12 * noise.noise(Vector((s * 0.7, f * 3.0, 2.9)))
            p = centre + side * math.copysign(reach, f)
            lift = -0.05 if abs(f) == 1.0 else 0.035 if abs(f) < 0.5 else 0.02
            row.append(b.bm.verts.new((p.x, p.y, ground.height(p.x, p.y) + lift + route.sink(s))))
        rows.append(row)
    for i in range(route.count - 1):
        v0, v1 = i / (route.count - 1), (i + 1) / (route.count - 1)
        for k in range(len(fractions) - 1):
            u0, u1 = (fractions[k] + 1) / 2, (fractions[k + 1] + 1) / 2
            b.face([rows[i][k], rows[i + 1][k], rows[i + 1][k + 1], rows[i][k + 1]], 0,
                   uvs=[(u0, v0), (u0, v1), (u1, v1), (u1, v0)])
    return b.mesh("%s_dirt" % SHAPE)


def ring(centre, radius, count, rng, stretch=1.0, spin=0.0, jitter=0.25, wobble=(0.8, 1.08)):
    turn = Matrix.Rotation(spin, 2)
    out = []
    for i in range(count):
        a = (i + rng.uniform(-jitter, jitter)) * 2 * math.pi / count
        r = radius * rng.uniform(*wobble)
        out.append(centre + turn @ Vector((math.cos(a) * r * stretch, math.sin(a) * r)))
    return out


def scaled(centre, outline, k, z):
    return [(centre.x + (p.x - centre.x) * k, centre.y + (p.y - centre.y) * k, z if isinstance(z, float) else z[i]) for i, p in enumerate(outline)]


def build_stone(b, ground, centre, radius, moss_angle, moss_bias):
    rng = b.rng
    n = 8
    outline = ring(centre, radius, n, rng, stretch=rng.uniform(1.0, 1.3), spin=rng.uniform(0, math.pi))
    rise = rng.uniform(0.025, 0.05)
    heights = [ground.height(p.x, p.y) for p in outline]
    rim = [b.bm.verts.new(v) for v in scaled(centre, outline, 1.0, [h + rise - 0.025 for h in heights])]
    top = [b.bm.verts.new(v) for v in scaled(centre, outline, 0.86, [h + rise for h in heights])]
    inner = [b.bm.verts.new((x, y, ground.height(x, y) + rise + 0.02)) for x, y, _ in scaled(centre, outline, 0.5, 0.0)]
    peak = b.bm.verts.new((centre.x, centre.y, ground.height(centre.x, centre.y) + rise + 0.028))
    base = [b.bm.verts.new(v) for v in scaled(centre, outline, 1.05, [h - 0.08 for h in heights])]
    face = rng.choice((STONE_LIGHT, STONE_LIGHT, STONE_COOL, STONE_WARM))
    moss = []
    for i in range(n):
        mid = ((outline[i] + outline[(i + 1) % n]) / 2 - centre).normalized()
        towards = mid.x * math.cos(moss_angle) + mid.y * math.sin(moss_angle)
        moss.append(0.75 * towards + moss_bias + 0.4 * noise.noise(Vector((mid.x * 2 + centre.x, mid.y * 2 + centre.y, 5.0))))
    covered = moss_bias > 0.4
    for i in range(n):
        j = (i + 1) % n
        mossy = moss[i] > 0.15
        creep = moss[i] > 0.6
        edge = MOSS_BRIGHT if mossy and rng.random() < 0.6 else MOSS_MID if mossy else LICHEN if rng.random() < 0.07 else face
        b.face([peak, inner[i], inner[j]], MOSS_BRIGHT if covered else face)
        b.face([inner[i], top[i], top[j], inner[j]], MOSS_MID if covered or creep else face)
        b.face([top[i], rim[i], rim[j], top[j]], edge)
        b.face([rim[i], base[i], base[j], rim[j]], MOSS_DEEP if mossy else STONE_SIDE)


def build_cushion(b, ground, centre, radius, height, stretch, spin, bright):
    rng = b.rng
    n = 9
    outline = ring(centre, radius, n, rng, stretch=stretch, spin=spin, jitter=0.2, wobble=(0.8, 1.12))
    rings = []
    for k, lift in ((1.0, -0.02), (0.78, height * 0.6), (0.42, height * 0.93)):
        points = scaled(centre, outline, k, 0.0)
        rings.append([b.bm.verts.new((x, y, ground.height(x, y) + lift)) for x, y, _ in points])
    top = b.bm.verts.new((centre.x, centre.y, ground.height(centre.x, centre.y) + height))
    upper = MOSS_BRIGHT if bright else MOSS_MID
    lower = MOSS_MID if bright else MOSS_DEEP
    for i in range(n):
        j = (i + 1) % n
        b.face([rings[0][i], rings[0][j], rings[1][j], rings[1][i]], lower)
        b.face([rings[1][i], rings[1][j], rings[2][j], rings[2][i]], upper if rng.random() < 0.5 else lower)
        b.face([rings[2][i], rings[2][j], top], upper)


def clear_of(stones, p, r):
    return all((p - q).length > r + qr + 0.05 for q, qr in stones)


def build_slabs(route, ground):
    rng = random.Random(SEED)
    b = Builder(rng)
    stones = []
    s = 0.7
    while s < route.length - 0.4:
        centre, side, width = route.at(s)
        near_home = route.length - s < 4.0
        if near_home or rng.random() > 0.16:
            count = 2 if rng.random() < (0.55 if near_home else 0.3) else 1
            slots = [rng.gauss(0, 0.12)] if count == 1 else [rng.uniform(-0.3, -0.16), rng.uniform(0.16, 0.3)]
            for slot in slots:
                radius = rng.uniform(0.27, 0.4) if near_home else rng.uniform(0.2, 0.33)
                for _ in range(6):
                    p = centre + side * (max(-0.3, min(0.3, slot)) * width) + Vector((rng.uniform(-0.06, 0.06), rng.uniform(-0.06, 0.06)))
                    if clear_of(stones, p, radius):
                        stones.append((p, radius))
                        break
                    radius *= 0.85
        s += rng.uniform(0.5, 0.78) if not near_home else rng.uniform(0.45, 0.6)
    moss_angle = math.pi / 2
    for p, radius in stones:
        bias = 0.5 * noise.noise(Vector((p.x * 0.35, p.y * 0.35, 9.0))) + rng.uniform(-0.2, 0.3)
        build_stone(b, ground, p, radius, moss_angle + rng.uniform(-0.8, 0.8), bias)
        if rng.random() < 0.65:
            a = moss_angle + rng.uniform(-1.2, 1.2)
            q = p + Vector((math.cos(a), math.sin(a))) * radius * 1.0
            build_cushion(b, ground, q, rng.uniform(0.12, 0.22), rng.uniform(0.025, 0.045), 1.5, a + math.pi / 2, rng.random() < 0.5)
    for (p, r), (q, qr) in zip(stones, stones[1:]):
        gap = (q - p).length - r - qr
        if 0.08 < gap < 0.8 and rng.random() < 0.55:
            m = p.lerp(q, (r + gap / 2) / (q - p).length)
            build_cushion(b, ground, m, max(0.1, min(0.28, gap * 0.7)), 0.025, 1.6, math.atan2(*(q - p).yx) + math.pi / 2, rng.random() < 0.6)
    cushions = 0
    s = 0.4
    while s < route.length - 0.3:
        centre, side, width = route.at(s)
        tangent = Vector((side.y, -side.x))
        for sign in (-1, 1):
            if rng.random() < 0.6:
                p = centre + side * sign * width / 2 * rng.uniform(0.72, 1.02)
                r = rng.uniform(0.15, 0.36)
                if clear_of(stones, p, r * 0.6):
                    build_cushion(b, ground, p, r, rng.uniform(0.04, 0.08), rng.uniform(1.2, 1.8),
                                  math.atan2(tangent.y, tangent.x), rng.random() < 0.45)
                    cushions += 1
        if rng.random() < 0.1:
            p = centre + side * rng.uniform(-0.15, 0.15) * width
            if clear_of(stones, p, 0.1):
                build_cushion(b, ground, p, rng.uniform(0.07, 0.12), 0.03, 1.2, rng.uniform(0, 3), True)
                cushions += 1
        s += 0.36
    print("PATH %d stones, %d edge cushions" % (len(stones), cushions))
    return b.mesh("%s_slabs" % SHAPE)


def blur(values, passes):
    for _ in range(passes):
        values = (values + np.roll(values, 1, 0) + np.roll(values, -1, 0) + np.roll(values, 1, 1) + np.roll(values, -1, 1)) / 5
    return values


def save_image(name, pixels):
    h, w, _ = pixels.shape
    image = bpy.data.images.new(name + "_paint", w, h, alpha=True)
    rgba = np.concatenate([np.clip(pixels, 0, 1), np.ones((h, w, 1))], axis=2)
    image.pixels.foreach_set(rgba.astype(np.float32).ravel())
    image.filepath_raw = os.path.join(TEXTURES, name + "_color.png")
    image.file_format = "PNG"
    image.save()
    bpy.data.images.remove(image)


def paint_slabs():
    rng = np.random.default_rng(SEED)
    w = 16
    pixels = np.zeros((16, w * len(CELLS), 3))
    for k, colour in enumerate(CELLS):
        shade = 1.0 + blur(rng.normal(0, 0.05, (16, w)), 2)[:, :, None]
        pixels[:, k * w:(k + 1) * w] = np.array(colour) * shade
    save_image(SLABS, pixels)


def paint_dirt(grass):
    rng = np.random.default_rng(SEED)
    h, w = 512, 64
    x = (np.arange(w) + 0.5) / w
    edge = np.abs(x - 0.5) * 2
    dirt = np.array((0.80, 0.69, 0.51))
    worn = np.array((0.71, 0.60, 0.44))
    rim = np.array((0.62, 0.58, 0.38))
    ruts = np.exp(-((edge - 0.42) / 0.12) ** 2)
    across = dirt + (worn - dirt) * ruts[:, None]
    blend = np.clip((edge - 0.62) / 0.3, 0, 1)
    across = across + (rim - across) * np.clip((edge - 0.55) / 0.2, 0, 1)[:, None] * (1 - blend[:, None])
    across = across * (1 - blend[:, None] ** 1.5) + grass * blend[:, None] ** 1.5
    pixels = np.repeat(across[None], h, axis=0)
    light = blur(rng.normal(0, 0.12, (h, w)), 6)
    pixels *= 1.0 + light[:, :, None]
    patch = blur(rng.normal(0, 1.0, (h // 8, w // 8)), 2)
    patch = np.kron(patch, np.ones((8, 8)))
    patch = blur(patch, 6)
    grassy = np.clip((patch - 0.25) * 3, 0, 0.6) * (1 - blend)[None, :]
    pixels = pixels * (1 - grassy[:, :, None]) + grass * grassy[:, :, None]
    save_image(DIRT, pixels)


def material(name):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nodes = m.node_tree.nodes
    bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    tex = next((n for n in nodes if n.type == "TEX_IMAGE"), None) or nodes.new("ShaderNodeTexImage")
    path = os.path.join(TEXTURES, name + "_color.png")
    tex.image = bpy.data.images.load(path, check_existing=True)
    tex.image.reload()
    m.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    m.use_fake_user = True
    return m


def main():
    ground = Ground()
    route = Route(bpy.data.meshes["b_slabs"])
    samples = [ground.colour(*(route.centre[i] + route.side[i] * route.width[i] * 0.75 * sign)) for i in range(0, route.count, 3) for sign in (-1, 1)]
    grass = np.mean(samples, axis=0)
    print("PATH length %.1f m, grass %s" % (route.length, np.round(grass, 3)))
    os.makedirs(TEXTURES, exist_ok=True)
    paint_slabs()
    paint_dirt(grass)
    slabs = build_slabs(route, ground)
    dirt = build_dirt(route, ground)
    ground.release()
    collection = bpy.data.collections.get(SHAPE) or bpy.data.collections.new(SHAPE)
    if collection.name not in bpy.context.scene.collection.children:
        bpy.context.scene.collection.children.link(collection)
    for mesh, name in ((slabs, SLABS), (dirt, DIRT)):
        mesh.materials.clear()
        mesh.materials.append(material(name))
        mesh.use_fake_user = False
        obj = bpy.data.objects.get(mesh.name) or bpy.data.objects.new(mesh.name, mesh)
        obj.data = mesh
        if obj.name not in collection.objects:
            collection.objects.link(obj)
        print("PATH %s: %d faces" % (mesh.name, len(mesh.polygons)))
    bpy.ops.wm.save_mainfile()


main()
