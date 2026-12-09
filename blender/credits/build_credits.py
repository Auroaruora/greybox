import json
import math
import os
import random
import sys

import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
ASSETS = os.path.join(REPO, "assets")
OUT = os.path.join(REPO, "captures", "credits")

with open(os.path.join(HERE, "credits.json")) as file:
    CONFIG = json.load(file)

FPS = CONFIG["fps"]
END = CONFIG["end"]
LAMP_ON = CONFIG["lampOn"]
TRAVEL = 0.22 - CONFIG["blocks"]["thanks"]["start"]
BLEND = os.path.join(HERE, "credits.blend")
FRAMES = os.path.join(OUT, "frames", "")
FOCAL = 85.0
DISTANCE = 30.0
KUWAHARA = 6

FAR_PROPS_SPEED = 0.8
MID_PROPS_SPEED = 0.92
FRONT_PROPS_SPEED = 1.08
KNOLL_SPEED = 1.3
FAR_SPEED = 0.32
NEAR_SPEED = 1.45


def seconds(t):
    return round(t * FPS) + 1


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def load_json(path):
    with open(path) as file:
        return json.load(file)


PALETTE = load_json(os.path.join(ASSETS, "materials", "palette.json"))


def engine_matrix(position, rotation):
    x, y, z = position
    rx, ry, rz = (math.radians(a) for a in rotation)
    location = Matrix.Translation((x, -z, y))
    turn = Matrix.Rotation(ry, 4, "Z") @ Matrix.Rotation(rx, 4, "X") @ Matrix.Rotation(-rz, 4, "Y")
    return location @ turn


def make_empty(name, parent=None, matrix=None):
    empty = bpy.data.objects.new(name, None)
    empty.empty_display_size = 0.2
    WORLD.objects.link(empty)
    if parent is not None:
        empty.parent = parent
    if matrix is not None:
        empty.matrix_world = matrix
    return empty


def make_collection(name):
    collection = bpy.data.collections.new(name)
    bpy.context.scene.collection.children.link(collection)
    return collection


def toon_material(name, color=None, texture=None):
    material = bpy.data.materials.get(name)
    if material is not None:
        return material
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    nodes.clear()
    output = nodes.new("ShaderNodeOutputMaterial")
    diffuse = nodes.new("ShaderNodeBsdfDiffuse")
    to_rgb = nodes.new("ShaderNodeShaderToRGB")
    ramp = nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.interpolation = "EASE"
    ramp.color_ramp.elements[0].position = 0.18
    ramp.color_ramp.elements[0].color = (0.42, 0.40, 0.56, 1.0)
    ramp.color_ramp.elements[1].position = 0.42
    ramp.color_ramp.elements[1].color = (1.08, 1.0, 0.92, 1.0)
    multiply = nodes.new("ShaderNodeMix")
    multiply.data_type = "RGBA"
    multiply.blend_type = "MULTIPLY"
    multiply.inputs[0].default_value = 1.0
    emission = nodes.new("ShaderNodeEmission")
    links.new(diffuse.outputs[0], to_rgb.inputs[0])
    links.new(to_rgb.outputs[0], ramp.inputs[0])
    links.new(ramp.outputs[0], multiply.inputs[7])
    if texture is not None:
        image = nodes.new("ShaderNodeTexImage")
        image.image = bpy.data.images.load(texture, check_existing=True)
        image.interpolation = "Closest"
        links.new(image.outputs[0], multiply.inputs[6])
    else:
        multiply.inputs[6].default_value = (*color, 1.0)
    links.new(multiply.outputs[2], emission.inputs[0])
    links.new(emission.outputs[0], output.inputs[0])
    return material


def bulb_material():
    material = bpy.data.materials.new("lampBulb")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    nodes.clear()
    output = nodes.new("ShaderNodeOutputMaterial")
    emission = nodes.new("ShaderNodeEmission")
    emission.inputs[0].default_value = (1.0, 0.82, 0.55, 1.0)
    material.node_tree.links.new(emission.outputs[0], output.inputs[0])
    strength = emission.inputs[1]
    for t, value in [(0.0, 0.15), (LAMP_ON, 0.15), (LAMP_ON + 0.08, 3.0), (LAMP_ON + 0.14, 0.8), (LAMP_ON + 0.25, 4.0)]:
        strength.default_value = value
        strength.keyframe_insert("default_value", frame=seconds(t))
    return material


def part_material(asset, doc, colour, part):
    choice = doc["colors"][colour]
    name = choice.get(part, choice.get("*"))
    if name == "bulb":
        return BULB
    own = doc.get("materials", {})
    if name in own:
        path = os.path.join(ASSETS, "models", asset, own[name]["color"])
        return toon_material(asset + "_" + name, texture=path)
    return toon_material("palette_" + name, color=PALETTE[name]["linear"])


def import_part(asset, shape, colour, part, holder, parent):
    doc = load_json(os.path.join(ASSETS, "models", asset, "asset.json"))
    path = os.path.join(ASSETS, "models", asset, shape + "_" + part + ".obj")
    bpy.ops.object.select_all(action="DESELECT")
    bpy.ops.wm.obj_import(filepath=path, forward_axis="NEGATIVE_Z", up_axis="Y")
    obj = bpy.context.selected_objects[0]
    for collection in list(obj.users_collection):
        collection.objects.unlink(obj)
    WORLD.objects.link(obj)
    obj.name = asset + "_" + part
    obj.data.transform(obj.matrix_basis)
    obj.matrix_basis = Matrix.Identity(4)
    obj.data.materials.clear()
    obj.data.materials.append(part_material(asset, doc, colour, part))
    for polygon in obj.data.polygons:
        polygon.use_smooth = False
    obj.parent = parent
    obj.matrix_parent_inverse = Matrix.Identity(4)
    obj.matrix_basis = holder
    return obj


def local_bounds(obj):
    corners = [Vector(c) for c in obj.bound_box]
    low = Vector((min(c.x for c in corners), min(c.y for c in corners), min(c.z for c in corners)))
    high = Vector((max(c.x for c in corners), max(c.y for c in corners), max(c.z for c in corners)))
    return low, high


def pivot_point(obj, kind):
    low, high = local_bounds(obj)
    center = (low + high) * 0.5
    if kind == "top":
        return Vector((center.x, center.y, high.z))
    if kind == "base":
        return Vector((center.x, center.y, low.z))
    return center


def set_keys(target, path, keys, smooth, offset_cycle=False):
    for t, value in keys:
        setattr(target, path, value)
        target.keyframe_insert(path, frame=1 + t * FPS)
    curves = [c for c in target.animation_data.action.fcurves if c.data_path == path]
    for curve in curves:
        for point in curve.keyframe_points:
            if smooth:
                point.interpolation = "SINE"
                point.easing = "EASE_IN_OUT"
            else:
                point.interpolation = "LINEAR"
        cycle = curve.modifiers.new("CYCLES")
        if offset_cycle:
            cycle.mode_before = "REPEAT_OFFSET"
            cycle.mode_after = "REPEAT_OFFSET"


def animate_part(obj, holder, pivot_kind, keys, smooth, offset_cycle=False):
    pivot_local = pivot_point(obj, pivot_kind)
    parent = obj.parent
    frame = holder.to_quaternion().to_matrix().to_4x4()
    pivot = make_empty(obj.name + "_pivot", parent)
    pivot.matrix_basis = Matrix.Translation(holder @ pivot_local) @ frame
    spin = make_empty(obj.name + "_spin", pivot)
    spin.rotation_mode = "YXZ"
    obj.parent = spin
    obj.matrix_basis = (pivot.matrix_basis).inverted() @ holder
    converted = []
    for t, (rx, ry, rz) in keys:
        converted.append((t, (math.radians(rx), math.radians(-rz), math.radians(ry))))
    set_keys(spin, "rotation_euler", converted, smooth, offset_cycle)


def add_wobble(root, seed, bob=0.06, yaw=7.0, base_yaw=0.0, tilt=0.0):
    rng = random.Random(seed)
    root.rotation_mode = "YXZ"
    root.rotation_euler = (0.0, math.radians(tilt), math.radians(base_yaw))
    root.keyframe_insert("location", index=2, frame=1)
    root.keyframe_insert("rotation_euler", index=2, frame=1)
    curves = root.animation_data.action.fcurves
    bob_curve = curves.find("location", index=2)
    generator = bob_curve.modifiers.new("FNGENERATOR")
    generator.function_type = "SIN"
    generator.amplitude = bob
    generator.phase_multiplier = 2 * math.pi / (FPS * rng.uniform(3.6, 4.6))
    generator.phase_offset = rng.uniform(0, 6.28)
    generator.use_additive = True
    yaw_curve = curves.find("rotation_euler", index=2)
    generator = yaw_curve.modifiers.new("FNGENERATOR")
    generator.function_type = "SIN"
    generator.amplitude = math.radians(yaw)
    generator.phase_multiplier = 2 * math.pi / (FPS * rng.uniform(8.0, 10.0))
    generator.phase_offset = rng.uniform(0, 6.28)
    generator.use_additive = True


def fit_group(root, container, height, width):
    bpy.context.view_layer.update()
    low = Vector((1e9, 1e9, 1e9))
    high = Vector((-1e9, -1e9, -1e9))
    for obj in container.children_recursive:
        if obj.type != "MESH" or obj.get("ignoreFit"):
            continue
        for corner in obj.bound_box:
            point = container.matrix_world.inverted() @ obj.matrix_world @ Vector(corner)
            low = Vector((min(low.x, point.x), min(low.y, point.y), min(low.z, point.z)))
            high = Vector((max(high.x, point.x), max(high.y, point.y), max(high.z, point.z)))
    size = high - low
    scale = min(height / size.z, width / max(size.x, size.y))
    center = (low + high) * 0.5
    container.matrix_basis = Matrix.Scale(scale, 4) @ Matrix.Translation(-center)
    return scale


def make_group(name, layer, x, track):
    root = make_empty(name, layer)
    root.location = (x, 0.0, -track * layer["speed"])
    container = make_empty(name + "_fit", root)
    return root, container


def build_desk(layer, x, track):
    root, container = make_group("desk", layer, x, track)
    lamp_holder = engine_matrix((0.0, 0.0, 0.0), (0.0, 35.0, 0.0))
    for part in ["base", "arm", "shade", "bulb"]:
        import_part("deskLamp", "d", "green2", part, lamp_holder, container)
    mug_holder = engine_matrix((0.2, 0.0, 0.06), (0.0, -30.0, 0.0)) @ Matrix.Scale(1.35, 4)
    mug = None
    for part in ["body", "coffee", "rim"]:
        obj = import_part("mug", "h", "warmGreyLight5", part, mug_holder, container)
        if part == "body":
            mug = obj
    scale = fit_group(root, container, 2.3, 2.5)
    bulb = bpy.data.objects["deskLamp_bulb"]
    bpy.context.view_layer.update()
    light_data = bpy.data.lights.new("lampLight", "POINT")
    light_data.color = (1.0, 0.78, 0.5)
    light_data.shadow_soft_size = 0.4
    light = bpy.data.objects.new("lampLight", light_data)
    WORLD.objects.link(light)
    light.parent = root
    light.matrix_world = bulb.matrix_world @ Matrix.Translation(pivot_point(bulb, "center"))
    for t, value in [(0.0, 0.0), (LAMP_ON, 0.0), (LAMP_ON + 0.08, 500.0), (LAMP_ON + 0.14, 120.0), (LAMP_ON + 0.25, 600.0)]:
        light_data.energy = value
        light_data.keyframe_insert("energy", frame=seconds(t))
    low, high = local_bounds(mug)
    top = mug.matrix_world @ Vector(((low.x + high.x) / 2, (low.y + high.y) / 2, high.z))
    add_steam(root, root.matrix_world.inverted() @ top)
    add_wobble(root, 1, bob=0.04, yaw=5.0, base_yaw=-10.0)


def soft_material(name, color, strength=1.0, falloff=2.2):
    material = bpy.data.materials.new(name)
    material.use_nodes = True
    material.surface_render_method = "BLENDED"
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    nodes.clear()
    output = nodes.new("ShaderNodeOutputMaterial")
    emission = nodes.new("ShaderNodeEmission")
    emission.inputs[0].default_value = (*color, 1.0)
    emission.inputs[1].default_value = strength
    transparent = nodes.new("ShaderNodeBsdfTransparent")
    weight = nodes.new("ShaderNodeLayerWeight")
    weight.inputs[0].default_value = 0.5
    edge = nodes.new("ShaderNodeMath")
    edge.operation = "POWER"
    edge.inputs[1].default_value = falloff
    invert = nodes.new("ShaderNodeMath")
    invert.operation = "SUBTRACT"
    invert.inputs[0].default_value = 1.0
    info = nodes.new("ShaderNodeObjectInfo")
    alpha = nodes.new("ShaderNodeMath")
    alpha.operation = "MULTIPLY"
    mix = nodes.new("ShaderNodeMixShader")
    links.new(weight.outputs["Facing"], edge.inputs[0])
    links.new(edge.outputs[0], invert.inputs[1])
    links.new(invert.outputs[0], alpha.inputs[0])
    links.new(info.outputs["Alpha"], alpha.inputs[1])
    links.new(alpha.outputs[0], mix.inputs[0])
    links.new(transparent.outputs[0], mix.inputs[1])
    links.new(emission.outputs[0], mix.inputs[2])
    links.new(mix.outputs[0], output.inputs[0])
    return material


def make_blob(name, parent, material, radius, location, collection=None):
    mesh = bpy.data.meshes.get("blob")
    if mesh is None:
        bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=12, radius=1.0)
        temp = bpy.context.active_object
        mesh = temp.data
        mesh.name = "blob"
        for polygon in mesh.polygons:
            polygon.use_smooth = True
        mesh.materials.append(None)
        bpy.data.objects.remove(temp)
    obj = bpy.data.objects.new(name, mesh)
    (collection or WORLD).objects.link(obj)
    obj.parent = parent
    obj.location = location
    obj.scale = (radius, radius, radius)
    obj.material_slots[0].link = "OBJECT"
    obj.material_slots[0].material = material
    obj.color = (1, 1, 1, 1)
    return obj


def add_steam(parent, top):
    material = soft_material("steam", (1.0, 0.96, 0.9), 1.2)
    period = 3.2
    for i in range(7):
        start = i * period / 7
        blob = make_blob("steam%d" % i, parent, material, 0.05, top)
        rng = random.Random(i)
        drift = rng.uniform(-0.08, 0.08)
        for k in range(5):
            u = k / 4
            t = start + u * period
            blob.location = (top.x + drift * u + 0.05 * math.sin(u * 5 + i), top.y, top.z + 0.05 + u * 0.75)
            r = 0.04 + u * 0.13
            blob.scale = (r, r, r * 1.3)
            blob.color = (1, 1, 1, [0.0, 0.32, 0.26, 0.14, 0.0][k])
            for path in ["location", "scale", "color"]:
                blob.keyframe_insert(path, frame=1 + t * FPS)
        for curve in blob.animation_data.action.fcurves:
            curve.modifiers.new("CYCLES")


def build_windmill(layer, x, track):
    root, container = make_group("windmill", layer, x, track)
    holder = Matrix.Identity(4)
    parts = {}
    for part in ["tower", "blades", "windows", "plants"]:
        parts[part] = import_part("windmill", "c", "storybook", part, holder, container)
    fit_group(root, container, 3.3, 2.7)
    animate_part(parts["blades"], holder, "center", [(0.0, (0, 0, 0)), (11.6, (0, 0, 360))], False, True)
    add_wobble(root, 2, yaw=6.0, base_yaw=160.0, tilt=4.0)


def build_chime(layer, x, track):
    root, container = make_group("chime", layer, x, track)
    holder = Matrix.Identity(4)
    chime = import_part("cottage", "c", "storybook", "chime", holder, container)
    fit_group(root, container, 1.7, 1.4)
    keys = load_json(os.path.join(ASSETS, "scenes", "hill", "animations.json"))["transforms"]["breeze"]["cottage01/chime"]["keys"]
    animate_part(chime, holder, "top", [(k["time"], k["rotate"]) for k in keys], True)
    add_wobble(root, 3, bob=0.05, yaw=8.0, base_yaw=10.0, tilt=6.0)


def build_knoll(layer, x, track):
    root, container = make_group("knoll", layer, x, track)
    tree_holder = engine_matrix((-6.76388, 12.38278, 54.66554), (0.0, 0.0, 0.0))
    tree = import_part("knollTree", "b", "painted", "tree", tree_holder, container)
    swing_holder = Matrix.Identity(4)
    swing = import_part("hillProps", "b", "main", "swing", swing_holder, container)
    fit_group(root, container, 3.2, 2.8)
    animate_part(tree, tree_holder, "base", [(0.0, (0, 0, 0)), (2.9, (0.6, 0, 0.4)), (5.8, (0, 0, 0))], True)
    animate_part(swing, swing_holder, "top", [(0.0, (-10, 0, 0)), (1.45, (10, 0, 0)), (2.9, (-10, 0, 0))], True)
    add_wobble(root, 4, yaw=6.0, base_yaw=-20.0, tilt=3.0)


def build_clothesline(layer, x, track):
    root, container = make_group("clothesline", layer, x, track)
    holder = engine_matrix((0.0, 0.0, 0.0), (0.0, 90.0, 0.0))
    import_part("clothesline", "b", "painted", "line", holder, container)
    clothes = import_part("clothesline", "b", "painted", "clothes", holder, container)
    fit_group(root, container, 1.7, 2.5)
    keys = load_json(os.path.join(ASSETS, "scenes", "hill", "animations.json"))["transforms"]["breeze"]["clothesline01/clothes"]["keys"]
    animate_part(clothes, holder, "top", [(k["time"], k["rotate"]) for k in keys], True)
    add_wobble(root, 5, yaw=6.0, base_yaw=-25.0, tilt=-5.0)


def build_cottage(layer, x, track):
    root, container = make_group("cottage", layer, x, track)
    holder = Matrix.Identity(4)
    for part in ["walls", "roof", "door", "windows", "plants"]:
        import_part("cottage", "c", "storybook", part, holder, container)
    fit_group(root, container, 2.6, 3.0)
    add_wobble(root, 7, bob=0.04, yaw=5.0, base_yaw=200.0, tilt=-4.0)


def build_sky(camera):
    width = DISTANCE * 3 * 36.0 / FOCAL
    bpy.ops.mesh.primitive_plane_add(size=1.0)
    plane = bpy.context.active_object
    for collection in list(plane.users_collection):
        collection.objects.unlink(plane)
    WORLD.objects.link(plane)
    plane.name = "sky"
    plane.parent = camera
    plane.location = (0.0, 0.0, -DISTANCE * 3)
    plane.scale = (width * 1.1, width * 1.1 * 9 / 16, 1.0)
    material = bpy.data.materials.new("sky")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    nodes.clear()
    output = nodes.new("ShaderNodeOutputMaterial")
    emission = nodes.new("ShaderNodeEmission")
    coords = nodes.new("ShaderNodeTexCoord")
    split = nodes.new("ShaderNodeSeparateXYZ")
    links.new(coords.outputs["Generated"], split.inputs[0])
    height = nodes.new("ShaderNodeMath")
    height.operation = "MULTIPLY_ADD"
    height.inputs[1].default_value = 0.28
    links.new(split.outputs["Y"], height.inputs[0])
    shift = height.inputs[2]
    for t, value in [(0.0, 0.72), (END, 0.0)]:
        shift.default_value = value
        shift.keyframe_insert("default_value", frame=seconds(t))
    make_linear(material.node_tree.animation_data.action.fcurves)
    ramp = nodes.new("ShaderNodeValToRGB")
    stops = [
        (0.0, (0.80, 0.60, 0.50)),
        (0.18, (0.62, 0.55, 0.58)),
        (0.36, (0.36, 0.44, 0.54)),
        (0.58, (0.20, 0.25, 0.38)),
        (0.8, (0.12, 0.13, 0.24)),
        (1.0, (0.08, 0.08, 0.16)),
    ]
    ramp.color_ramp.interpolation = "B_SPLINE"
    ramp.color_ramp.elements[0].position = stops[0][0]
    ramp.color_ramp.elements[0].color = (*stops[0][1], 1)
    ramp.color_ramp.elements[1].position = stops[-1][0]
    ramp.color_ramp.elements[1].color = (*stops[-1][1], 1)
    for position, color in stops[1:-1]:
        element = ramp.color_ramp.elements.new(position)
        element.color = (*color, 1)
    links.new(height.outputs[0], ramp.inputs[0])
    center = nodes.new("ShaderNodeMath")
    center.operation = "SUBTRACT"
    center.inputs[1].default_value = 0.5
    links.new(split.outputs["X"], center.inputs[0])
    distance = nodes.new("ShaderNodeMath")
    distance.operation = "ABSOLUTE"
    links.new(center.outputs[0], distance.inputs[0])
    lane = nodes.new("ShaderNodeMapRange")
    lane.inputs[1].default_value = 0.08
    lane.inputs[2].default_value = 0.26
    lane.inputs[3].default_value = 0.78
    lane.inputs[4].default_value = 1.0
    lane.interpolation_type = "SMOOTHSTEP"
    links.new(distance.outputs[0], lane.inputs[0])
    darken = nodes.new("ShaderNodeMix")
    darken.data_type = "RGBA"
    darken.blend_type = "MULTIPLY"
    darken.inputs[0].default_value = 1.0
    links.new(ramp.outputs[0], darken.inputs[6])
    links.new(lane.outputs[0], darken.inputs[7])
    links.new(darken.outputs[2], emission.inputs[0])
    links.new(emission.outputs[0], output.inputs[0])
    plane.data.materials.append(material)


def build_far(layer):
    rng = random.Random(7)
    star = soft_material("star", (1.0, 0.95, 0.82), 3.0)
    for i in range(46):
        x = rng.uniform(-7.5, 7.5)
        z = rng.uniform(-2.2, 4.5)
        if abs(x) < 2.6:
            continue
        blob = make_blob("star%d" % i, layer, star, rng.uniform(0.018, 0.04), (x, 6.0, z))
        phase = rng.uniform(0, 3)
        for k, alpha in enumerate([0.35, 1.0, 0.35]):
            blob.color = (1, 1, 1, alpha * rng.uniform(0.6, 1.0))
            blob.keyframe_insert("color", frame=1 + (phase + k * 1.4) * FPS)
        blob.animation_data.action.fcurves[3].modifiers.new("CYCLES")
    cloud = soft_material("cloud", (1.0, 0.86, 0.76), 0.85)
    for i in range(9):
        side = -1 if i % 2 == 0 else 1
        cx = side * rng.uniform(3.9, 7.2)
        cz = -TRAVEL * FAR_SPEED + rng.uniform(-2.8, 0.6)
        for j in range(5):
            r = rng.uniform(0.35, 0.7)
            blob = make_blob("cloud%d_%d" % (i, j), layer, cloud, r, (cx + rng.uniform(-0.9, 0.9), 8.0, cz + rng.uniform(-0.15, 0.25)))
            blob.scale = (r * 1.7, r, r * 0.8)
            blob.color = (1, 1, 1, rng.uniform(0.18, 0.32))


def build_near(layer):
    rng = random.Random(11)
    mote = soft_material("mote", (1.0, 0.86, 0.62), 1.4)
    for i in range(14):
        side = -1 if i % 2 == 0 else 1
        x = side * rng.uniform(3.4, 6.5)
        z = rng.uniform(-TRAVEL * NEAR_SPEED - 2, 3)
        blob = make_blob("mote%d" % i, layer, mote, rng.uniform(0.025, 0.05), (x, -6.0, z))
        blob.color = (1, 1, 1, rng.uniform(0.12, 0.28))


def make_linear(curves):
    for curve in curves:
        for point in curve.keyframe_points:
            point.interpolation = "LINEAR"
        curve.update()


def make_layer(name, speed):
    layer = make_empty(name)
    layer["speed"] = speed
    for t, value in [(0.0, 0.0), (END, TRAVEL * speed)]:
        layer.location.z = value
        layer.keyframe_insert("location", index=2, frame=seconds(t))
    make_linear([layer.animation_data.action.fcurves.find("location", index=2)])
    return layer


def set_engine(scene):
    for engine in ["BLENDER_EEVEE_NEXT", "BLENDER_EEVEE"]:
        try:
            scene.render.engine = engine
            return
        except TypeError:
            continue


def build_compositor(scene):
    scene.use_nodes = True
    tree = scene.node_tree
    tree.nodes.clear()
    world = tree.nodes.new("CompositorNodeRLayers")
    kuwahara = tree.nodes.new("CompositorNodeKuwahara")
    for attr, value in [("variation", "ANISOTROPIC"), ("size", KUWAHARA), ("uniformity", 4), ("sharpness", 0.5), ("eccentricity", 1.0)]:
        if hasattr(kuwahara, attr):
            setattr(kuwahara, attr, value)
        elif attr.capitalize() in kuwahara.inputs:
            kuwahara.inputs[attr.capitalize()].default_value = value
    tree.links.new(world.outputs["Image"], kuwahara.inputs[0])
    composite = tree.nodes.new("CompositorNodeComposite")
    tree.links.new(kuwahara.outputs[0], composite.inputs[0])


def build():
    global WORLD, BULB
    reset()
    scene = bpy.context.scene
    scene.name = "credits"
    scene.render.fps = FPS
    scene.frame_start = 1
    scene.frame_end = seconds(END)
    scene.render.resolution_x = 1920
    scene.render.resolution_y = 1080
    scene.render.film_transparent = False
    scene.view_settings.view_transform = "Standard"
    set_engine(scene)
    WORLD = make_collection("World")
    BULB = bulb_material()

    world = bpy.data.worlds.new("ambient")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.34, 0.34, 0.46, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.6
    scene.world = world

    camera_data = bpy.data.cameras.new("camera")
    camera_data.lens = FOCAL
    camera_data.clip_end = 400
    camera = bpy.data.objects.new("camera", camera_data)
    scene.collection.objects.link(camera)
    camera.location = (0.0, -DISTANCE, 0.0)
    camera.rotation_euler = (math.radians(90), 0, 0)
    scene.camera = camera

    sun_data = bpy.data.lights.new("sun", "SUN")
    sun_data.energy = 3.2
    sun_data.color = (1.0, 0.92, 0.82)
    sun = bpy.data.objects.new("sun", sun_data)
    WORLD.objects.link(sun)
    sun.rotation_euler = (math.radians(50), math.radians(-35), math.radians(-30))

    build_sky(camera)
    far_props = make_layer("farPropsLayer", FAR_PROPS_SPEED)
    mid_props = make_layer("midPropsLayer", MID_PROPS_SPEED)
    front_props = make_layer("frontPropsLayer", FRONT_PROPS_SPEED)
    knoll_props = make_layer("knollLayer", KNOLL_SPEED)
    far = make_layer("farLayer", FAR_SPEED)
    near = make_layer("nearLayer", NEAR_SPEED)
    build_desk(mid_props, -4.6, 1.6)
    build_windmill(mid_props, 4.2, 5.1)
    build_cottage(far_props, -4.5, 7.2)
    build_chime(far_props, 4.8, 9.55)
    build_clothesline(front_props, -4.6, 11.8)
    build_knoll(knoll_props, 4.1, 15.2)
    build_far(far)
    build_near(near)
    build_compositor(scene)
    scene.frame_set(1)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=BLEND, compress=True)


def render_stills(times, percent):
    scene = bpy.context.scene
    scene.render.resolution_percentage = percent
    os.makedirs(OUT, exist_ok=True)
    for t in times:
        scene.frame_set(seconds(t))
        scene.render.filepath = os.path.join(OUT, "still_%04.1fs.png" % t)
        bpy.ops.render.render(write_still=True)


def render_animation(preview):
    scene = bpy.context.scene
    scene.render.resolution_percentage = 34 if preview else 100
    if preview:
        scene.eevee.taa_render_samples = 4
        for node in scene.node_tree.nodes:
            if node.bl_idname == "CompositorNodeKuwahara":
                if hasattr(node, "size"):
                    node.size = 2
                else:
                    node.inputs["Size"].default_value = 2
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = FRAMES.rstrip("/") + "_preview/" if preview else FRAMES
    bpy.ops.render.render(animation=True)


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    build()
    if args and args[0] == "stills":
        times = [float(t) for t in args[1].split(",")]
        percent = int(args[2]) if len(args) > 2 else 50
        render_stills(times, percent)
    elif args and args[0] in ("anim", "preview"):
        render_animation(args[0] == "preview")


main()
