import math
import os
import random
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
SHAPE = "c"
SEED = 11

PALETTE = [
    ("plaster", (0.94, 0.90, 0.81)),
    ("plasterShade", (0.86, 0.81, 0.71)),
    ("stone", (0.72, 0.69, 0.62)),
    ("stoneDark", (0.55, 0.55, 0.54)),
    ("roof", (0.66, 0.28, 0.20)),
    ("roofDark", (0.54, 0.22, 0.16)),
    ("roofLight", (0.76, 0.36, 0.25)),
    ("wood", (0.47, 0.32, 0.21)),
    ("woodDark", (0.30, 0.21, 0.15)),
    ("woodLight", (0.64, 0.48, 0.32)),
    ("canvas", (0.95, 0.92, 0.84)),
    ("canvasShade", (0.86, 0.82, 0.72)),
    ("trim", (0.97, 0.96, 0.92)),
    ("teal", (0.27, 0.53, 0.53)),
    ("tealDark", (0.20, 0.41, 0.42)),
    ("glass", (0.26, 0.35, 0.46)),
    ("leaf", (0.38, 0.55, 0.25)),
    ("leafDark", (0.25, 0.40, 0.20)),
    ("red", (0.86, 0.32, 0.30)),
    ("white", (0.97, 0.95, 0.90)),
    ("yellow", (0.98, 0.84, 0.40)),
    ("hydrangea", (0.56, 0.64, 0.86)),
    ("lilac", (0.74, 0.62, 0.86)),
    ("brass", (0.92, 0.68, 0.24)),
    ("turquoise", (0.10, 0.60, 0.66)),
    ("band", (0.88, 0.30, 0.28)),
    ("cord", (0.36, 0.26, 0.20)),
    ("pink", (0.95, 0.62, 0.66)),
]
CELL = {name: i for i, (name, _) in enumerate(PALETTE)}
COLUMNS, ROWS, SIZE = 8, 4, 8


class Part:
    def __init__(self, rng):
        self.rng = rng
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")

    def mark(self):
        for f in self.bm.faces:
            f.tag = True

    def paint(self, start, cells, smooth=False):
        for f in self.bm.faces:
            if f.tag:
                continue
            f.tag = True
            f.smooth = smooth
            cell = CELL[cells(f) if callable(cells) else cells if isinstance(cells, str) else self.rng.choice(cells)]
            col, row = cell % COLUMNS, cell // COLUMNS
            for loop in f.loops:
                loop[self.uv].uv = ((col + 0.5 + self.rng.uniform(-0.25, 0.25)) / COLUMNS,
                                    (row + 0.5 + self.rng.uniform(-0.25, 0.25)) / ROWS)

    def box(self, matrix, cells, smooth=False):
        start = self.mark()
        bmesh.ops.create_cube(self.bm, size=1.0, matrix=matrix)
        self.paint(start, cells, smooth)

    def cube(self, centre, size, cells, turn=0.0, smooth=False):
        self.box(Matrix.Translation(centre) @ Matrix.Rotation(turn, 4, "Z") @ Matrix.Diagonal((*size, 1)), cells, smooth)

    def tube(self, matrix, radius1, radius2, depth, segments, cells, smooth=False):
        start = self.mark()
        bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=segments,
                              radius1=radius1, radius2=radius2, depth=depth, matrix=matrix)
        self.paint(start, cells, smooth)

    def blob(self, centre, radius, squash, cells, subdivisions=1):
        start = self.mark()
        bmesh.ops.create_icosphere(self.bm, subdivisions=subdivisions, radius=radius,
                                   matrix=Matrix.Translation(centre) @ Matrix.Diagonal((1, 1, squash, 1)))
        self.paint(start, cells, smooth=True)

    def lathe(self, cx, cy, profile, segments, cells, smooth=False, spin=0.0):
        rings = []
        for z, r in profile:
            rings.append([self.bm.verts.new((cx + r * math.cos(spin + 2 * math.pi * i / segments),
                                             cy + r * math.sin(spin + 2 * math.pi * i / segments), z))
                          for i in range(segments)])
        start = self.mark()
        for k in range(len(rings) - 1):
            for i in range(segments):
                j = (i + 1) % segments
                self.bm.faces.new([rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]])
        if profile[0][1] > 0:
            self.bm.faces.new(list(reversed(rings[0])))
        if profile[-1][1] > 1e-6:
            self.bm.faces.new(rings[-1])
        self.paint(start, cells, smooth)

    def prism(self, points, x0, x1, cells):
        start = self.mark()
        left = [self.bm.verts.new((x0, y, z)) for y, z in points]
        right = [self.bm.verts.new((x1, y, z)) for y, z in points]
        n = len(points)
        self.bm.faces.new(list(reversed(left)))
        self.bm.faces.new(right)
        for i in range(n):
            j = (i + 1) % n
            self.bm.faces.new([left[i], left[j], right[j], right[i]])
        self.paint(start, cells)

    def finish(self, name, material):
        bmesh.ops.remove_doubles(self.bm, verts=self.bm.verts, dist=1e-5)
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces)
        old = bpy.data.objects.get(name)
        if old:
            bpy.data.objects.remove(old, do_unlink=True)
        if bpy.data.meshes.get(name):
            bpy.data.meshes[name].name = name + "_old"
        mesh = bpy.data.meshes.new(name)
        self.bm.to_mesh(mesh)
        self.bm.free()
        mesh.materials.append(material)
        stale = bpy.data.meshes.get(name + "_old")
        if stale:
            bpy.data.meshes.remove(stale)
        obj = bpy.data.objects.new(name, mesh)
        collection(SHAPE).objects.link(obj)
        print("BUILD %s: %d faces" % (name, len(mesh.polygons)))


def collection(name):
    c = bpy.data.collections.get(name)
    if c is None:
        c = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(c)
    return c


def paint_atlas(path):
    rng = np.random.default_rng(SEED)
    pixels = np.ones((ROWS * SIZE, COLUMNS * SIZE, 4))
    for i, (_, colour) in enumerate(PALETTE):
        col, row = i % COLUMNS, i // COLUMNS
        shade = 1.0 + rng.normal(0, 0.025, (SIZE, SIZE, 1))
        pixels[row * SIZE:(row + 1) * SIZE, col * SIZE:(col + 1) * SIZE, :3] = np.clip(np.array(colour) * shade, 0, 1)
    image = bpy.data.images.new(os.path.basename(path), COLUMNS * SIZE, ROWS * SIZE, alpha=True)
    image.pixels.foreach_set(pixels.astype(np.float32).ravel())
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    bpy.data.images.remove(image)


def material(name, path):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nodes = m.node_tree.nodes
    bsdf = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
    tex = next((n for n in nodes if n.type == "TEX_IMAGE"), None) or nodes.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(path, check_existing=True)
    tex.image.reload()
    tex.interpolation = "Closest"
    m.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    return m


def textured(asset, name):
    folder = os.path.join(REPO, "assets", "models", asset, "textures")
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, name + "_color.png")
    paint_atlas(path)
    return material(name, path)


def facing(phi, r, z):
    return Vector((math.cos(phi) * r, math.sin(phi) * r, z))


def surface_box(part, cx, cy, phi, r, z, size, cells):
    p = Vector((cx, cy, 0)) + facing(phi, r, z)
    part.cube(p, size, cells, turn=phi - math.pi / 2)


TOWER_X, TOWER_Y = -3.65, 1.3
BODY = [(0.7, 1.52), (2.5, 1.43), (4.5, 1.29), (6.5, 1.1)]
HUB_Z = 7.15
HUB_Y = TOWER_Y + 1.95
SAIL = 4.6


def body_radius(z):
    for (z0, r0), (z1, r1) in zip(BODY, BODY[1:]):
        if z <= z1:
            return r0 + (r1 - r0) * (z - z0) / (z1 - z0)
    return BODY[-1][1]


def tower_window(tower, windows, phi, z, rng):
    r = body_radius(z)
    surface_box(tower, TOWER_X, TOWER_Y, phi, r - 0.02, z, (0.66, 0.16, 0.9), "trim")
    surface_box(windows, TOWER_X, TOWER_Y, phi, r + 0.05, z, (0.46, 0.08, 0.7), "glass")
    surface_box(tower, TOWER_X, TOWER_Y, phi, r + 0.1, z, (0.05, 0.04, 0.7), "trim")
    surface_box(tower, TOWER_X, TOWER_Y, phi, r + 0.1, z + 0.05, (0.46, 0.04, 0.05), "trim")
    surface_box(tower, TOWER_X, TOWER_Y, phi, r + 0.08, z - 0.5, (0.78, 0.22, 0.08), "wood")


def build_windmill():
    rng = random.Random(SEED)
    mat = textured("windmill", "windmillC")
    tower, blades, windows, plants = Part(rng), Part(rng), Part(rng), Part(rng)
    tower.lathe(TOWER_X, TOWER_Y, [(0.0, 1.74), (0.38, 1.72), (0.72, 1.66)], 16, ["stone", "stone", "stoneDark"])
    tower.lathe(TOWER_X, TOWER_Y, [(0.7, 1.53), (1.6, 1.48)] + BODY[1:], 16,
                lambda f: "stone" if f.calc_center_median().z < 1.6 and rng.random() < 0.35 else "plasterShade" if rng.random() < 0.15 else "plaster")
    tower.lathe(TOWER_X, TOWER_Y, [(6.42, 1.2), (6.68, 1.2)], 16, "woodDark")
    tower.lathe(TOWER_X, TOWER_Y, [(6.66, 1.4), (6.82, 1.42), (7.25, 1.32), (7.75, 1.02), (8.15, 0.62), (8.38, 0.22), (8.44, 0.0)], 16,
                ["roof", "roof", "roofDark", "roofLight"], smooth=True, spin=0.1)
    tower.cube((TOWER_X, TOWER_Y, 8.7), (0.07, 0.07, 0.6), "woodDark")
    tower.blob((TOWER_X, TOWER_Y, 9.0), 0.11, 1.0, "brass")
    for phi, z in ((math.radians(95), 3.1), (math.radians(140), 5.0), (math.radians(215), 3.6), (math.radians(265), 2.4)):
        tower_window(tower, windows, phi, z, rng)
    door = math.pi
    surface_box(tower, TOWER_X, TOWER_Y, door, 1.66, 1.05, (1.15, 0.2, 2.1), "stone")
    surface_box(tower, TOWER_X, TOWER_Y, door, 1.74, 1.0, (0.9, 0.08, 1.9), "teal")
    for k in (-0.22, 0.22):
        p = Vector((TOWER_X, TOWER_Y, 0)) + facing(door, 1.79, 1.0) + Vector((0, k, 0))
        tower.cube(p, (0.03, 0.03, 1.8), "tealDark")
    tower.blob(Vector((TOWER_X, TOWER_Y, 0)) + facing(door, 1.82, 1.0) + Vector((0, 0.3, 0)), 0.05, 1.0, "brass", 1)
    surface_box(tower, TOWER_X, TOWER_Y, door, 2.0, 0.09, (1.2, 0.55, 0.18), "stone")

    shaft = Matrix.Translation((TOWER_X, (TOWER_Y + 0.9 + HUB_Y) / 2, HUB_Z)) @ Matrix.Rotation(math.pi / 2, 4, "X")
    blades.tube(shaft, 0.16, 0.16, HUB_Y - TOWER_Y - 0.9, 10, "woodDark")
    hub = Matrix.Translation((TOWER_X, HUB_Y + 0.15, HUB_Z)) @ Matrix.Rotation(math.pi / 2, 4, "X")
    blades.tube(hub, 0.36, 0.3, 0.34, 10, "woodDark")
    blades.blob((TOWER_X, HUB_Y + 0.36, HUB_Z), 0.22, 1.0, "roof")
    for k in range(4):
        theta = math.pi / 4 + k * math.pi / 2

        def sail(u, w, y, su, sy, sw, cells):
            m = (Matrix.Translation((TOWER_X, HUB_Y + y, HUB_Z)) @ Matrix.Rotation(-theta, 4, "Y")
                 @ Matrix.Translation((u, 0, w)) @ Matrix.Diagonal((su, sy, sw, 1)))
            blades.box(m, cells)

        rail = (0.95 + SAIL - 0.1) / 2
        sail(SAIL / 2, 0.0, 0.14, SAIL, 0.14, 0.17, "woodDark")
        sail(rail, 1.2, 0.2, SAIL - 1.05, 0.06, 0.07, "wood")
        sail(rail, 0.13, 0.2, SAIL - 1.05, 0.06, 0.07, "wood")
        sail(SAIL - 0.12, 0.66, 0.2, 0.07, 0.06, 1.15, "wood")
        for i in range(9):
            sail(1.05 + i * (SAIL - 1.3) / 8, 0.66, 0.22, 0.05, 0.05, 1.12, "woodLight")
        sail(rail, 0.66, 0.12, SAIL - 1.15, 0.02, 1.02, ["canvas", "canvas", "canvasShade"])

    for phi in (1.9, 2.25, 2.6, 3.55, 3.9, 4.3, 4.65):
        base = Vector((TOWER_X, TOWER_Y, 0)) + facing(phi, 1.85, 0.25)
        r = rng.uniform(0.38, 0.55)
        plants.blob(base, r, 0.8, ["leaf", "leaf", "leafDark"])
        for _ in range(4):
            a = rng.uniform(0, 2 * math.pi)
            plants.cube(base + Vector((math.cos(a) * r * 0.75, math.sin(a) * r * 0.75, r * 0.45 + rng.uniform(-0.1, 0.1))),
                        (0.09, 0.09, 0.09), rng.choice(("white", "yellow", "pink")), turn=a)
    box = Vector((TOWER_X, TOWER_Y, 0)) + facing(math.radians(95), body_radius(3.1) + 0.2, 2.45)
    plants.cube(box, (0.75, 0.24, 0.2), "wood", turn=math.radians(5))
    for i in range(4):
        p = box + Vector(((i - 1.5) * 0.18, 0, 0.18))
        plants.blob(p, 0.13, 0.8, "leaf")
        plants.cube(p + Vector((0.02, 0.06, 0.1)), (0.08, 0.08, 0.08), rng.choice(("red", "white")))

    tower.finish("c_tower", mat)
    blades.finish("c_blades", mat)
    windows.finish("c_windows", mat)
    plants.finish("c_plants", mat)
    hub_world = Vector((TOWER_X, HUB_Y, HUB_Z))
    print("HUB", [round(v, 3) for v in hub_world])


W, D = 2.2, 1.95
EAVE_Z, RIDGE_Z = 2.95, 5.2
CHIME = Vector((-1.12, 2.76, 2.5))
CHIME_SCALE = 0.8


def roof_plane(roof, rng, x0, x1, y0, z0, y1, z1, rows, cols):
    run = Vector((0, y1 - y0, z1 - z0))
    length = run.length
    slope = math.atan2(z1 - z0, y1 - y0)
    for r in range(rows):
        t = (r + 0.5) / rows
        for c in range(cols):
            x = x0 + (x1 - x0) * (c + 0.5 + (0.5 if r % 2 else 0)) / cols
            if x > x1 + 0.01:
                continue
            centre = Vector((x, y0, z0)) + run * t + Vector((0, 0, 0.08 + rng.uniform(-0.015, 0.015)))
            m = (Matrix.Translation(centre) @ Matrix.Rotation(slope + rng.uniform(-0.04, 0.04), 4, "X")
                 @ Matrix.Rotation(rng.uniform(-0.03, 0.03), 4, "Z")
                 @ Matrix.Diagonal(((x1 - x0) / cols * 1.02, length / rows * 1.15, 0.1, 1)))
            roof.box(m, ["roof", "roof", "roof", "roofDark", "roofLight"])


def house_window(walls, windows, plants, rng, x, y, z, side, shutters, flowers):
    out = Vector((0, side, 0))
    walls.cube(Vector((x, y, z)) + out * 0.02, (0.92, 0.1, 1.2), "trim")
    windows.cube(Vector((x, y, z)) + out * 0.05, (0.7, 0.06, 0.98), "glass")
    walls.cube(Vector((x, y, z)) + out * 0.09, (0.05, 0.04, 0.98), "trim")
    walls.cube(Vector((x, y, z + 0.08)) + out * 0.09, (0.7, 0.04, 0.05), "trim")
    walls.cube(Vector((x, y, z - 0.62)) + out * 0.1, (1.02, 0.22, 0.08), "wood")
    if shutters:
        for s in (-1, 1):
            walls.cube(Vector((x + s * 0.68, y, z)) + out * 0.06, (0.42, 0.05, 1.12), "teal")
            for k in (-0.3, 0.3):
                walls.cube(Vector((x + s * 0.68, y, z + k)) + out * 0.09, (0.36, 0.03, 0.06), "tealDark")
    if flowers:
        box = Vector((x, y, z - 0.78)) + out * 0.2
        plants.cube(box, (0.96, 0.26, 0.22), "wood")
        for i in range(5):
            p = box + Vector(((i - 2) * 0.19 + rng.uniform(-0.03, 0.03), 0, 0.16))
            plants.blob(p, 0.13, 0.85, ["leaf", "leafDark"])
            for _ in range(2):
                plants.cube(p + Vector((rng.uniform(-0.08, 0.08), side * rng.uniform(0.02, 0.1), rng.uniform(0.04, 0.12))),
                            (0.08, 0.08, 0.08), rng.choice(("red", "red", "white", "pink")), turn=rng.uniform(0, 1))


def build_chime(chime):
    top = CHIME
    chime.cube(top + Vector((0, 0, -0.03)), (0.14, 0.14, 0.06), "woodDark")
    chime.cube(top + Vector((0, 0, -0.13)), (0.02, 0.02, 0.16), "cord")
    chime.tube(Matrix.Translation(top + Vector((0, 0, -0.24))), 0.2, 0.2, 0.06, 12, "wood")
    lengths = (0.62, 0.5, 0.7, 0.46, 0.56, 0.66)
    for i, length in enumerate(lengths):
        a = i * 2 * math.pi / len(lengths)
        p = top + Vector((math.cos(a) * 0.14, math.sin(a) * 0.14, -0.3 - length / 2))
        chime.cube(top + Vector((math.cos(a) * 0.14, math.sin(a) * 0.14, -0.285)), (0.012, 0.012, 0.03), "cord")
        chime.tube(Matrix.Translation(p), 0.028, 0.028, length, 8, "brass", smooth=True)
    chime.cube(top + Vector((0, 0, -0.5)), (0.012, 0.012, 0.46), "cord")
    chime.tube(Matrix.Translation(top + Vector((0, 0, -0.62))), 0.09, 0.09, 0.04, 10, "woodLight")
    chime.cube(top + Vector((0, 0, -0.78)), (0.012, 0.012, 0.3), "cord")
    sheet = [(-0.13, -0.93), (0.13, -0.93), (0.16, -1.08), (0.1, -1.24), (0.0, -1.3), (-0.1, -1.24), (-0.16, -1.08)]
    start = chime.mark()
    front = [chime.bm.verts.new(top + Vector((x, 0.015, z))) for x, z in sheet]
    back = [chime.bm.verts.new(top + Vector((x, -0.015, z))) for x, z in sheet]
    chime.bm.faces.new(front)
    chime.bm.faces.new(list(reversed(back)))
    for i in range(len(sheet)):
        j = (i + 1) % len(sheet)
        chime.bm.faces.new([front[j], front[i], back[i], back[j]])
    chime.paint(start, "turquoise")
    chime.cube(top + Vector((0, 0, -1.04)), (0.3, 0.036, 0.05), "band")
    bmesh.ops.scale(chime.bm, vec=(CHIME_SCALE,) * 3, space=Matrix.Translation(-top), verts=chime.bm.verts)


def build_cottage():
    rng = random.Random(SEED + 1)
    mat = textured("cottage", "cottageC")
    walls, roof, door, windows, plants, chime = (Part(rng) for _ in range(6))
    walls.cube((0, 0, 0.25), (2 * W + 0.1, 2 * D + 0.1, 0.5), "stoneDark")
    for side, (length, fixed, along) in enumerate(((2 * W + 0.2, D + 0.05, "x"), (2 * W + 0.2, -D - 0.05, "x"), (2 * D + 0.2, W + 0.05, "y"), (2 * D + 0.2, -W - 0.05, "y"))):
        t = -length / 2
        row = 0
        while t < length / 2 - 0.05:
            size = min(rng.uniform(0.35, 0.7), length / 2 - t)
            for level, z in enumerate((0.13, 0.38)):
                offset = 0.18 if level else 0.0
                a, b = t + offset, min(t + offset + size, length / 2)
                if b - a < 0.08:
                    continue
                mid = (a + b) / 2
                centre = (mid, fixed, z) if along == "x" else (fixed, mid, z)
                dims = (b - a - 0.03, 0.12, 0.22) if along == "x" else (0.12, b - a - 0.03, 0.22)
                walls.cube(centre, dims, ["stone", "stone", "stoneDark"])
            t += size
            row += 1
    walls.cube((0, 0, 0.5 + (EAVE_Z - 0.5) / 2), (2 * W, 2 * D, EAVE_Z - 0.5),
               lambda f: "plasterShade" if rng.random() < 0.12 else "plaster")
    walls.prism([(-D, EAVE_Z), (D, EAVE_Z), (0, RIDGE_Z)], -W, W, "plaster")
    walls.cube((0, 0, EAVE_Z), (2 * W + 0.06, 2 * D + 0.06, 0.12), "woodDark")
    walls.cube((1.35, -0.9, 4.9), (0.62, 0.62, 2.6), ["stone", "stoneDark"])
    walls.cube((1.35, -0.9, 6.25), (0.78, 0.78, 0.12), "woodDark")
    walls.cube((1.35, -0.9, 6.33), (0.4, 0.4, 0.06), "stoneDark")

    over = 0.32
    roof_plane(roof, rng, -W - over, W + over, D + 0.5, EAVE_Z - 0.18, 0.0, RIDGE_Z + 0.12, 7, 10)
    roof_plane(roof, rng, -W - over, W + over, -D - 0.5, EAVE_Z - 0.18, 0.0, RIDGE_Z + 0.12, 7, 10)
    roof.cube((0, 0, RIDGE_Z + 0.3), (2 * W + 2 * over + 0.1, 0.34, 0.16), "roofDark")
    roof_plane(roof, rng, -1.3, 1.3, 2.95, 2.68, D, 3.05, 2, 5)

    walls.cube((0, 2.8, 2.55), (2.3, 0.12, 0.12), "wood")
    for s in (-1, 1):
        walls.cube((s * 1.1, D + 0.42, 2.55), (0.12, 0.84, 0.12), "wood")
        m = Matrix.Translation((s * 1.1, D + 0.3, 2.3)) @ Matrix.Rotation(math.radians(-45), 4, "X") @ Matrix.Diagonal((0.1, 0.1, 0.7, 1))
        walls.box(m, "wood")
    walls.cube((0, D + 0.3, 0.25), (1.4, 0.6, 0.5), "stone")
    walls.cube((0, D + 0.03, 1.55), (1.16, 0.06, 2.12), "wood")
    door.cube((0, D + 0.06, 1.47), (0.92, 0.06, 1.94), "teal")
    for k in (-0.23, 0.23):
        door.cube((k, D + 0.1, 1.47), (0.025, 0.03, 1.86), "tealDark")
    door.cube((0, D + 0.1, 1.2), (0.025, 0.03, 1.32), "tealDark")
    door.cube((0, D + 0.1, 2.32), (0.025, 0.03, 0.16), "tealDark")
    door.cube((0, D + 0.1, 2.05), (0.4, 0.03, 0.3), "glass")
    door.blob((0.32, D + 0.13, 1.4), 0.045, 1.0, "brass", 1)

    for x in (-1.45, 1.45):
        house_window(walls, windows, plants, rng, x, D, 1.85, 1, True, True)
    for x in (-1.2, 1.2):
        house_window(walls, windows, plants, rng, x, -D, 1.85, -1, False, False)
    for sx in (-1, 1):
        m = Matrix.Translation((sx * (W + 0.03), 0, 3.95)) @ Matrix.Rotation(math.pi / 2, 4, "Y")
        walls.tube(m, 0.36, 0.36, 0.08, 10, "trim")
        windows.tube(Matrix.Translation((sx * (W + 0.07), 0, 3.95)) @ Matrix.Rotation(math.pi / 2, 4, "Y"), 0.27, 0.27, 0.06, 10, "glass")

    for base, colours in (((-1.75, D + 0.55, 0.3), ("hydrangea", "lilac")), ((1.05, D + 0.6, 0.25), ("hydrangea", "lilac")),
                          ((-2.45, D + 0.4, 0.3), ("white", "yellow")), ((2.45, D + 0.35, 0.35), ("red", "pink"))):
        p = Vector(base)
        for _ in range(3):
            q = p + Vector((rng.uniform(-0.25, 0.25), rng.uniform(-0.12, 0.12), 0))
            r = rng.uniform(0.3, 0.42)
            plants.blob(q, r, 0.8, ["leaf", "leaf", "leafDark"])
            for _ in range(4):
                a = rng.uniform(0, 2 * math.pi)
                plants.blob(q + Vector((math.cos(a) * r * 0.6, math.sin(a) * r * 0.6, r * 0.5)), rng.uniform(0.1, 0.15), 0.9, rng.choice(colours), 1)
    for k in range(7):
        z = 0.6 + k * 0.38
        p = Vector((W + 0.12, D - 0.25 - rng.uniform(0, 0.4), z))
        plants.blob(p, rng.uniform(0.2, 0.28), 1.0, ["leaf", "leafDark"])
        if rng.random() < 0.7:
            plants.cube(p + Vector((0.18, rng.uniform(-0.1, 0.1), 0.05)), (0.08, 0.08, 0.08), rng.choice(("pink", "red", "white")))

    build_chime(chime)
    walls.finish("c_walls", mat)
    roof.finish("c_roof", mat)
    door.finish("c_door", mat)
    windows.finish("c_windows", mat)
    plants.finish("c_plants", mat)
    chime.finish("c_chime", mat)
    print("CHIME", [round(v, 3) for v in CHIME])


def build_props():
    base = collection("b")
    for obj in list(collection("a").objects):
        part = obj.name.split("_", 1)[1]
        name = "b_" + part
        if part == "chime" or bpy.data.objects.get(name):
            continue
        mesh = obj.data.copy()
        mesh.name = name
        base.objects.link(bpy.data.objects.new(name, mesh))
    print("PROPS b: %d parts" % len(base.objects))


def main():
    asset = sys.argv[sys.argv.index("--") + 1]
    {"windmill": build_windmill, "cottage": build_cottage, "hillProps": build_props}[asset]()
    bpy.ops.wm.save_mainfile()


main()
