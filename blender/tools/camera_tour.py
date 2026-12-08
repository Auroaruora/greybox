import json
import math
import os
import sys

import bpy
from mathutils import Matrix, Quaternion, Vector

HERE = os.path.dirname(os.path.abspath(globals().get("__file__") or bpy.path.abspath("//tools/camera_tour.py")))
sys.path.insert(0, HERE)
import space

REPO = os.path.dirname(os.path.dirname(HERE))
SCENES = os.path.join(REPO, "assets", "scenes")
FPS = 24
COLLECTION = "Tour"
PREVIEW = "tourCam"
LINE = "tourLine"
MIX = "tourMix"
MIX_RATE = 44100
T = {"scene": "hill", "camera": "tour", "lighting": "day"}


def animations_path():
    return os.path.join(SCENES, T["scene"], "animations.json")


def read_animations():
    return json.load(open(animations_path()))


def tour_collection():
    c = bpy.data.collections.get(COLLECTION)
    if c is None:
        c = bpy.data.collections.new(COLLECTION)
        bpy.context.scene.collection.children.link(c)
    return c


def key_objects():
    return sorted((o for o in tour_collection().objects if "time" in o), key=lambda o: o["time"])


def set_pose(o, position, rotation, height):
    o.location = position
    o.rotation_mode = "QUATERNION"
    o.rotation_quaternion = rotation
    o.data.sensor_fit = "VERTICAL"
    o.data.angle = math.radians(height)


def pose_of(o):
    o.rotation_mode = "QUATERNION"
    return o.location.copy(), o.rotation_quaternion.normalized(), math.degrees(o.data.angle)


def blender_pose(view):
    look = space.to_blender_direction(view["look"])
    up = space.to_blender_direction(view["up"])
    right = look.cross(up).normalized()
    up = right.cross(look).normalized()
    turn = Matrix((right, up, -look)).transposed()
    return space.to_blender_point(view["position"]), turn.to_quaternion(), view["heightAngle"]


def engine_view(position, rotation, height):
    turn = rotation.to_matrix()
    return {"position": space.to_engine_point(position),
            "look": space.to_engine_direction(turn @ Vector((0, 0, -1))),
            "up": space.to_engine_direction(turn @ Vector((0, 1, 0))),
            "heightAngle": round(height, space.ANGLE_DIGITS)}


def new_key(index, time, position, rotation, height):
    name = "tourKey.%02d" % index
    o = bpy.data.objects.new(name, bpy.data.cameras.new(name))
    o["time"] = float(time)
    o.data.display_size = 0.6
    set_pose(o, position, rotation, height)
    tour_collection().objects.link(o)
    return o


def clear_keys():
    for o in list(tour_collection().objects):
        if "time" in o:
            data = o.data
            bpy.data.objects.remove(o)
            if data and data.users == 0:
                bpy.data.cameras.remove(data)


def renumber():
    for i, o in enumerate(key_objects()):
        o.name = "tmpTourKey.%02d" % i
    for i, o in enumerate(key_objects()):
        o.name = "tourKey.%02d" % i


def set_markers(keys):
    markers = bpy.context.scene.timeline_markers
    for m in list(markers):
        if m.name.startswith("light:"):
            markers.remove(m)
    for k in keys:
        markers.new("light:" + k["state"], frame=frame_of(k["time"]))


def light_keys():
    found = [(m.frame, m.name[len("light:"):]) for m in bpy.context.scene.timeline_markers if m.name.startswith("light:")]
    return [{"time": round(time_of(f), 3), "state": s} for f, s in sorted(found)]


def frame_of(time):
    return 1 + round(time * FPS)


def time_of(frame):
    return (frame - 1) / FPS


def load():
    data = read_animations()
    clear_keys()
    for i, k in enumerate(data["camera"][T["camera"]]["keys"]):
        new_key(i, k["time"], *blender_pose(k))
    set_markers(data["lighting"][T["lighting"]]["keys"])
    bake()


def slerp(a, b, u):
    d = a.dot(b)
    if d < 0:
        b, d = -b, -d
    if d > 0.9995:
        q = Quaternion([x + (y - x) * u for x, y in zip(a, b)])
        q.normalize()
        return q
    theta = math.acos(min(1.0, d))
    s = math.sin(theta)
    wa, wb = math.sin((1 - u) * theta) / s, math.sin(u * theta) / s
    q = Quaternion([wa * x + wb * y for x, y in zip(a, b)])
    q.normalize()
    return q


def mix(a, b, u):
    return (a[0].lerp(b[0], u), slerp(a[1], b[1], u), a[2] + (b[2] - a[2]) * u)


def build_nodes(times, points):
    nodes = [[p, p, p] for p in points]
    for i in range(1, len(points) - 1):
        before, after = times[i] - times[i - 1], times[i + 1] - times[i]
        if before <= 0 or after <= 0:
            continue
        ratio = after / before
        mirrored = mix(points[i - 1], points[i], 1 + ratio)
        aim = mix(mirrored, points[i + 1], 0.5)
        out = mix(points[i], aim, 1 / 3)
        nodes[i][2] = out
        nodes[i][1] = mix(points[i], out, -1 / ratio)
    return nodes


def evaluate(times, nodes, time):
    if time <= times[0]:
        return nodes[0][0]
    if time >= times[-1]:
        return nodes[-1][0]
    i = max(j for j in range(len(times)) if times[j] <= time)
    u = (time - times[i]) / (times[i + 1] - times[i])
    p0, p1, p2, p3 = nodes[i][0], nodes[i][2], nodes[i + 1][1], nodes[i + 1][0]
    a, b, c = mix(p0, p1, u), mix(p1, p2, u), mix(p2, p3, u)
    return mix(mix(a, b, u), mix(b, c, u), u)


def preview_camera():
    o = bpy.data.objects.get(PREVIEW)
    if o is None:
        o = bpy.data.objects.new(PREVIEW, bpy.data.cameras.new(PREVIEW))
        tour_collection().objects.link(o)
    o.data.sensor_fit = "VERTICAL"
    o.data.clip_end = 3000
    return o


def draw_line(samples):
    curve = bpy.data.curves.get(LINE) or bpy.data.curves.new(LINE, "CURVE")
    curve.splines.clear()
    curve.dimensions = "3D"
    spline = curve.splines.new("POLY")
    spline.points.add(len(samples) - 1)
    for p, s in zip(spline.points, samples):
        p.co = (*s, 1)
    o = bpy.data.objects.get(LINE)
    if o is None:
        o = bpy.data.objects.new(LINE, curve)
        tour_collection().objects.link(o)
    o.hide_select = True


def fcurves_of(owner):
    data = owner.animation_data
    try:
        from bpy_extras import anim_utils
        return anim_utils.action_get_channelbag_for_slot(data.action, data.action_slot).fcurves
    except (ImportError, AttributeError):
        return data.action.fcurves


def write_curves(owner, channels):
    owner.animation_data_clear()
    for path in {p for p, _ in channels}:
        owner.keyframe_insert(path, frame=1)
    curves = fcurves_of(owner)
    for (path, index), points in channels.items():
        curve = curves.find(path, index=index)
        curve.keyframe_points.clear()
        curve.keyframe_points.add(len(points))
        curve.keyframe_points.foreach_set("co", [v for p in points for v in p])
        curve.keyframe_points.foreach_set("interpolation", [1] * len(points))
        curve.update()


def path_of(back):
    keys = key_objects()
    times = [k["time"] for k in keys]
    poses = [pose_of(k) for k in keys]
    if back:
        times = [times[-1] - t for t in reversed(times)]
        poses = poses[::-1]
    return times, build_nodes(times, poses)


def bake(back=False):
    if len(key_objects()) < 2:
        return
    times, nodes = path_of(back)
    cam = preview_camera()
    cam.rotation_mode = "QUATERNION"
    last = frame_of(times[-1])
    channels = {("location", i): [] for i in range(3)}
    channels.update({("rotation_quaternion", i): [] for i in range(4)})
    lens = []
    samples = []
    previous = None
    for f in range(1, last + 1):
        position, rotation, height = evaluate(times, nodes, time_of(f))
        if previous is not None and previous.dot(rotation) < 0:
            rotation = -rotation
        previous = rotation
        for i in range(3):
            channels[("location", i)].append((f, position[i]))
        for i in range(4):
            channels[("rotation_quaternion", i)].append((f, rotation[i]))
        lens.append((f, cam.data.sensor_height / 2 / math.tan(math.radians(height) / 2)))
        samples.append(position)
    write_curves(cam, channels)
    write_curves(cam.data, {("lens", 0): lens})
    draw_line(samples)
    scene = bpy.context.scene
    scene.render.fps = FPS
    scene.frame_start, scene.frame_end = 1, last


def reversed_keys(keys, length, fields):
    return [dict({"time": round(length - k["time"], 3)}, **{f: k[f] for f in fields}) for k in reversed(keys)]


def key_line(k):
    return "        " + json.dumps(k, separators=(", ", ": "))


def block(name, keys):
    return '    "%s": {"keys": [\n%s\n      ]}' % (name, ",\n".join(key_line(k) for k in keys))


def export():
    keys = key_objects()
    tour = [dict({"time": round(k["time"], 3)}, **engine_view(*pose_of(k))) for k in keys]
    length = tour[-1]["time"]
    back = reversed_keys(tour, length, ("position", "look", "up", "heightAngle"))
    day = light_keys()
    day_back = reversed_keys(day, length, ("state",))
    text = open(animations_path()).read()
    data = json.loads(text)
    camera = dict(data["camera"])
    camera[T["camera"]], camera[T["camera"] + "Back"] = tour, back
    lighting = dict(data["lighting"])
    lighting[T["lighting"]], lighting[T["lighting"] + "Back"] = day, day_back
    head = text[:text.index('  "camera": {')]
    tail = text[text.index('  "transforms": {'):]
    camera_text = '  "camera": {\n' + ",\n".join(block(n, k["keys"] if isinstance(k, dict) else k) for n, k in camera.items()) + "\n  },\n"
    lighting_text = '  "lighting": {\n' + ",\n".join(block(n, k["keys"] if isinstance(k, dict) else k) for n, k in lighting.items()) + "\n  },\n"
    result = head + camera_text + lighting_text + tail
    json.loads(result)
    with open(animations_path() + ".tmp", "w") as f:
        f.write(result)
    os.replace(animations_path() + ".tmp", animations_path())
    return length


def view_matrix(context):
    for area in context.screen.areas:
        if area.type == "VIEW_3D":
            return area.spaces.active.region_3d.view_matrix.inverted(), area.spaces.active.lens
    return None, None


class TOUR_OT_load(bpy.types.Operator):
    bl_idname = "tour.load"
    bl_label = "Load"

    def execute(self, context):
        load()
        return {"FINISHED"}


class TOUR_OT_bake(bpy.types.Operator):
    bl_idname = "tour.bake"
    bl_label = "Bake preview"

    def execute(self, context):
        renumber()
        bake()
        return {"FINISHED"}


class TOUR_OT_export(bpy.types.Operator):
    bl_idname = "tour.export"
    bl_label = "Export"

    def execute(self, context):
        length = export()
        self.report({"INFO"}, "Wrote tour, tourBack, day, dayBack (%.1f s)" % length)
        return {"FINISHED"}


class TOUR_OT_key_here(bpy.types.Operator):
    bl_idname = "tour.key_here"
    bl_label = "Key from view"

    def execute(self, context):
        matrix, lens = view_matrix(context)
        if matrix is None:
            return {"CANCELLED"}
        keys = key_objects()
        height = math.degrees(2 * math.atan(36 / (2 * lens) / (16 / 9))) if lens else 40.0
        o = new_key(len(keys), time_of(context.scene.frame_current), matrix.to_translation(), matrix.to_quaternion(), height)
        renumber()
        bake()
        context.view_layer.objects.active = o
        return {"FINISHED"}


def audio_loops():
    path = os.path.join(SCENES, T["scene"], "audio.json")
    if not os.path.exists(path):
        return {}
    return json.load(open(path)).get("loops", {})


def music_loop():
    return next(((name, loop) for name, loop in audio_loops().items() if "music/" in loop["file"]), None)


def read_wave(path):
    import wave
    import numpy
    with wave.open(path) as w:
        frames = numpy.frombuffer(w.readframes(w.getnframes()), dtype=numpy.int16).astype(numpy.float32) / 32768
        channels = w.getnchannels()
    return frames.reshape(-1, channels).mean(axis=1)


def write_wave(path, stereo):
    import wave
    import numpy
    data = (numpy.clip(stereo, -1, 1) * 32767).astype(numpy.int16)
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(MIX_RATE)
        w.writeframes(data.tobytes())


def render_mix(back):
    import numpy
    times, nodes = path_of(back)
    frame_times = numpy.array([time_of(f) for f in range(1, frame_of(times[-1]) + 1)])
    poses = [evaluate(times, nodes, t) for t in frame_times]
    count = int(times[-1] * MIX_RATE)
    sample_times = numpy.arange(count) / MIX_RATE
    out = numpy.zeros((count, 2), numpy.float32)
    for loop in audio_loops().values():
        if not loop["file"].endswith(".wav"):
            continue
        signal = numpy.resize(read_wave(os.path.join(REPO, "assets", loop["file"])), count) * loop.get("volume", 1.0)
        if "position" not in loop:
            out += signal[:, None]
            continue
        x, y, z = loop["position"]
        source = Vector((x, -z, y))
        near, far = loop.get("near", 1.0), loop.get("far", 10.0)
        gains, pans = [], []
        for position, rotation, height in poses:
            offset = source - position
            distance = offset.length
            gains.append(1 - (min(max(distance, near), far) - near) / (far - near))
            pans.append(offset.normalized().dot(rotation @ Vector((1, 0, 0))) if distance > 1e-6 else 0.0)
        gain = numpy.interp(sample_times, frame_times, gains)
        pan = numpy.interp(sample_times, frame_times, pans)
        out[:, 0] += signal * gain * numpy.minimum(1, 1 - pan)
        out[:, 1] += signal * gain * numpy.minimum(1, 1 + pan)
    path = os.path.join(bpy.app.tempdir, "%s_%s.wav" % (MIX, "back" if back else "tour"))
    write_wave(path, out)
    return path


def mix_strip(scene, back):
    strips = strips_of(scene)
    old = strips.get(MIX)
    if old is not None:
        strips.remove(old)
    for sound in [s for s in bpy.data.sounds if s.name.startswith(MIX) and s.users == 0]:
        bpy.data.sounds.remove(sound)
    return strips.new_sound(MIX, render_mix(back), 2, 1)


def strips_of(scene):
    editor = scene.sequence_editor or scene.sequence_editor_create()
    return editor.strips if hasattr(editor, "strips") else editor.sequences


def music_strip(scene):
    found = music_loop()
    if found is None:
        return None
    name, loop = found
    strips = strips_of(scene)
    strip = strips.get(name)
    if strip is None:
        strip = strips.new_sound(name, os.path.join(REPO, "assets", loop["file"]), 1, 1)
        strip.volume = loop.get("volume", 1.0)
    return strip


def mute_music(scene, *args):
    if scene.sequence_editor is None:
        return
    found = music_loop()
    for name in [found[0] if found else None, MIX]:
        strip = strips_of(scene).get(name) if name else None
        if strip is not None:
            strip.mute = True


class TOUR_OT_view(bpy.types.Operator):
    bl_idname = "tour.view"
    bl_label = "Look through tour"

    back: bpy.props.BoolProperty(default=False)

    def execute(self, context):
        scene = context.scene
        if context.screen.is_animation_playing:
            bpy.ops.screen.animation_cancel(restore_frame=False)
            mute_music(scene)
            return {"FINISHED"}
        bake(self.back)
        scene.camera = preview_camera()
        for area in context.screen.areas:
            if area.type == "VIEW_3D":
                area.spaces.active.region_3d.view_perspective = "CAMERA"
        for strip in [music_strip(scene), mix_strip(scene, self.back)]:
            if strip is not None:
                strip.mute = False
        scene.sync_mode = "AUDIO_SYNC"
        scene.frame_set(1)
        bpy.ops.screen.animation_play()
        return {"FINISHED"}


class TOUR_PT_panel(bpy.types.Panel):
    bl_label = "Tour"
    bl_space_type = "VIEW_3D"
    bl_region_type = "UI"
    bl_category = "Tour"

    def draw(self, context):
        layout = self.layout
        row = layout.row()
        row.operator("tour.load")
        row.operator("tour.export")
        layout.operator("tour.bake")
        row = layout.row()
        row.operator("tour.view").back = False
        row.operator("tour.view", text="Look through back").back = True
        layout.operator("tour.key_here")
        o = context.active_object
        if o is not None and "time" in o:
            layout.prop(o, '["time"]', text=o.name + " time")
            layout.prop(o.data, "angle", text="Height angle")


CLASSES = [TOUR_OT_load, TOUR_OT_bake, TOUR_OT_export, TOUR_OT_key_here, TOUR_OT_view, TOUR_PT_panel]


def register():
    for cls in CLASSES:
        if hasattr(bpy.types, cls.__name__):
            bpy.utils.unregister_class(getattr(bpy.types, cls.__name__))
        bpy.utils.register_class(cls)
    handlers = getattr(bpy.app.handlers, "animation_playback_post", None)
    if handlers is not None:
        for handler in [h for h in handlers if h.__name__ == "mute_music"]:
            handlers.remove(handler)
        handlers.append(mute_music)


register()
