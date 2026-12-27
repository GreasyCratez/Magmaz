"""Optional art bake (Blender 5.x), after python tools/panel_paint.py:

    blender -b -P tools/render_plates.py -- --page ALL [--draft]
    blender -b -P tools/render_plates.py -- --page LAVA [--draft]

Writes tools/chassis/plate_<slug>.png (checked in; the normal MPC build never runs Blender) and chassis/pointer.json:
where a knob's cap sits relative to its place on the panel.

The instrument: a matte volcanic-basalt obsidian panel with warm ash-ivory silkscreen print between two charred
redwood-cedar (Shou Sugi Ban) cheeks; matte black knurled knobs on a flared skirt with a forged rose-copper collar
and flat obsidian cap; recessed dark obsidian glass read-outs beside every knob; on LAVA the Caldera viewport (a
forged copper-bronze frame around deep obsidian glass; the five live volcanic voice chambers glow behind it in the
skin). Supports rendering one page or ALL pages in a single Blender launch for fast GPU Cycles baking.
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Vector

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import panel_geom as G  # noqa: E402

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
DRAFT = "--draft" in ARGS
PAGE_ARG = ARGS[ARGS.index("--page") + 1] if "--page" in ARGS else "ALL"
TARGETS = G.PAGES if PAGE_ARG == "ALL" else PAGE_ARG.split(",")
OUT = TOOLS / "chassis"
T = math.radians(G.TILT)
ST, CT = math.sin(T), math.cos(T)
Z = G.PANEL_Z
PMAP = G.param_map(G.load_params())


def wx(px):
    return (px - G.W / 2.0) / G.PPU


def wy(py, z):
    return ((G.H / 2.0 - py) / G.PPU - z * ST) / CT


def srgb(c):
    return tuple(((v / 255.0) / 12.92) if v / 255.0 <= 0.04045 else (((v / 255.0) + 0.055) / 1.055) ** 2.4 for v in c)


def render_one(page):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 40 if DRAFT else 260
    scene.cycles.use_denoising = True
    prefs = bpy.context.preferences.addons["cycles"].preferences
    for backend in ("OPTIX", "CUDA", "HIP", "METAL"):
        try:
            prefs.compute_device_type = backend
            prefs.refresh_devices()
            if any(dev.type == backend for dev in prefs.devices):
                for dev in prefs.devices:
                    dev.use = dev.type == backend
                scene.cycles.device = "GPU"
                break
        except (TypeError, RuntimeError):
            continue
    scene.render.resolution_x, scene.render.resolution_y = G.W, G.H
    scene.render.resolution_percentage = 100
    scene.render.image_settings.color_mode = "RGB"
    scene.world = bpy.data.worlds.new("Dim studio")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.18, 0.16, 0.16, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.55
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.view_settings.exposure = 0.30

    def material(name, color, metal=0.0, rough=0.4, coat=0.0, spec=None):
        m = bpy.data.materials.new(name)
        m.use_nodes = True
        p = m.node_tree.nodes["Principled BSDF"]
        p.inputs["Base Color"].default_value = (*color, 1)
        p.inputs["Metallic"].default_value = metal
        p.inputs["Roughness"].default_value = rough
        if coat:
            p.inputs["Coat Weight"].default_value = coat
            p.inputs["Coat Roughness"].default_value = 0.10
        if spec is not None:
            p.inputs["Specular IOR Level"].default_value = spec
        return m

    def grain(m, scale, strength):
        nt = m.node_tree
        noise = nt.nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = scale
        noise.inputs["Detail"].default_value = 5.0
        bump = nt.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = strength
        bump.inputs["Distance"].default_value = 0.01
        nt.links.new(noise.outputs["Fac"], bump.inputs["Height"])
        nt.links.new(bump.outputs["Normal"], nt.nodes["Principled BSDF"].inputs["Normal"])
        return m

    PANEL = srgb((16, 14, 15))
    black = material("Knob black", (0.011, 0.010, 0.011), 0.0, 0.35, 0.28)
    captop = material("Knob cap", (0.010, 0.009, 0.010), 0.0, 0.46, 0.0, 0.35)
    # Forged volcanic copper-bronze: distinctly warm rose-copper metallic sheen
    copper = material("Forged copper", (0.86, 0.44, 0.25), 1.0, 0.22)
    bezel = material("Copper bezel", (0.82, 0.42, 0.24), 1.0, 0.24)
    screw_m = material("Copper screw", (0.72, 0.38, 0.22), 1.0, 0.30)
    rim = material("Window rim", (0.007, 0.005, 0.005), 0.0, 0.26, 0.42)
    slot = material("Slot", (0.002, 0.002, 0.002), 0.0, 0.8)
    glass = material("Read-out glass", (0.010, 0.004, 0.003), 0.0, 0.15, 0.0, 0.6)
    lens = material("Window glass", (0.005, 0.002, 0.002), 0.0, 0.10, 0.0, 0.18)
    base = material("Chassis", (0.009, 0.008, 0.009), 0.0, 0.6)

    def projected(m, picture, x0, y0, w, h, z, top_only=None):
        nt = m.node_tree
        bsdf = nt.nodes["Principled BSDF"]
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (G.PPU / w, G.PPU * CT / h, 1)
        mp.inputs["Location"].default_value = ((G.W / 2.0 - x0) / w, 1.0 - (G.H / 2.0 - y0) / h + z * ST * G.PPU / h, 0)
        tex = nt.nodes.new("ShaderNodeTexImage")
        tex.image = bpy.data.images.load(str(OUT / picture))
        tex.extension = "EXTEND"
        tex.interpolation = "Cubic"
        nt.links.new(geo.outputs["Position"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], tex.inputs["Vector"])
        out = tex.outputs["Color"]
        if top_only is not None:
            sep = nt.nodes.new("ShaderNodeSeparateXYZ")
            top = nt.nodes.new("ShaderNodeMapRange")
            top.inputs["From Min"].default_value, top.inputs["From Max"].default_value = 0.55, 0.90
            mix = nt.nodes.new("ShaderNodeMix")
            mix.data_type = "RGBA"
            mix.inputs["A"].default_value = (*top_only, 1)
            nt.links.new(geo.outputs["Normal"], sep.inputs["Vector"])
            nt.links.new(sep.outputs["Z"], top.inputs["Value"])
            nt.links.new(top.outputs["Result"], mix.inputs["Factor"])
            nt.links.new(out, mix.inputs["B"])
            out = mix.outputs["Result"]
        nt.links.new(out, bsdf.inputs["Base Color"])
        return m

    def charred_cedar():
        """Charred volcanic redwood-cedar: rich deep ember mahogany grain along the cheek with satin oil sheen."""
        m = material("Charred cedar", (0.07, 0.025, 0.014), 0.0, 0.30, 0.52)
        nt = m.node_tree
        bsdf = nt.nodes["Principled BSDF"]
        geo = nt.nodes.new("ShaderNodeNewGeometry")
        mp = nt.nodes.new("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = (5.4, 0.30, 5.4)
        wave = nt.nodes.new("ShaderNodeTexWave")
        wave.wave_type = "BANDS"
        wave.bands_direction = "X"
        wave.inputs["Scale"].default_value = 1.8
        wave.inputs["Distortion"].default_value = 7.5
        wave.inputs["Detail"].default_value = 4.5
        wave.inputs["Detail Scale"].default_value = 1.5
        fine = nt.nodes.new("ShaderNodeTexNoise")
        fine.inputs["Scale"].default_value = 28.0
        fine.inputs["Detail"].default_value = 6.0
        add = nt.nodes.new("ShaderNodeMath")
        add.operation = "MULTIPLY_ADD"
        add.inputs[1].default_value = 0.36
        ramp = nt.nodes.new("ShaderNodeValToRGB")
        e = ramp.color_ramp.elements
        e[0].position, e[0].color = 0.16, (*srgb((36, 15, 11)), 1)
        e[1].position, e[1].color = 0.94, (*srgb((142, 58, 32)), 1)
        mid = ramp.color_ramp.elements.new(0.54)
        mid.color = (*srgb((84, 32, 20)), 1)
        bump = nt.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.065
        bump.inputs["Distance"].default_value = 0.01
        nt.links.new(geo.outputs["Position"], mp.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], wave.inputs["Vector"])
        nt.links.new(mp.outputs["Vector"], fine.inputs["Vector"])
        nt.links.new(fine.outputs["Fac"], add.inputs[0])
        nt.links.new(wave.outputs["Fac"], add.inputs[2])
        nt.links.new(add.outputs["Value"], ramp.inputs["Fac"])
        nt.links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])
        nt.links.new(fine.outputs["Fac"], bump.inputs["Height"])
        nt.links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
        return m

    def finish(o, name, mat, bevel=0.0, segments=4):
        o.name = name
        o.data.materials.append(mat)
        if bevel:
            mod = o.modifiers.new("Rolled edge", "BEVEL")
            mod.width, mod.segments = bevel, segments
            normal = o.modifiers.new("Machined normals", "WEIGHTED_NORMAL")
            normal.keep_sharp = True
        return o

    def box(name, loc, dims, mat, bevel=0.03, segments=4):
        bpy.ops.mesh.primitive_cube_add(size=1, location=loc)
        o = bpy.context.object
        o.dimensions = dims
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
        return finish(o, name, mat, bevel, segments)

    def slab(name, x0, y0, x1, y1, z1, h, mat, bevel=0.03, segments=4):
        ya, yb = wy(y0, z1), wy(y1, z1)
        return box(name, (wx((x0 + x1) / 2.0), (ya + yb) / 2.0, z1 - h / 2.0),
                   ((x1 - x0) / G.PPU, ya - yb, h), mat, bevel, segments)

    def lathe(name, x, y, z0, profile, mat, flutes=0, depth=0.0, seg=240):
        bm = bmesh.new()
        loops = []
        for zf, rf, kw in profile:
            loop = []
            for i in range(seg):
                a = i * math.tau / seg
                g = (0.5 - 0.5 * math.cos(flutes * a)) ** 1.6 if flutes else 0.0
                r = rf * (1.0 - depth * kw * g)
                loop.append(bm.verts.new((r * math.cos(a), r * math.sin(a), zf)))
            loops.append(loop)
        for la, lb in zip(loops, loops[1:]):
            for i in range(seg):
                j = (i + 1) % seg
                bm.faces.new((la[i], la[j], lb[j], lb[i]))
        bm.faces.new(loops[-1])
        bm.faces.new(list(reversed(loops[0])))
        me = bpy.data.meshes.new(name)
        bm.to_mesh(me)
        bm.free()
        for f in me.polygons:
            f.use_smooth = len(f.vertices) == 4
        o = bpy.data.objects.new(name, me)
        o.location = (x, y, z0)
        scene.collection.objects.link(o)
        me.materials.append(mat)
        return o

    R, KH = G.KNOB

    def knob(px, py):
        x, y = wx(px), wy(py, Z)
        h = KH
        lathe("Knob skirt", x, y, Z, [(0, 0.965 * R, 0), (0.03 * h, R, 0), (0.09 * h, R, 0),
                                      (0.13 * h, 0.95 * R, 0), (0.22 * h, 0.76 * R, 0), (0.24 * h, 0.70 * R, 0)], black)
        lathe("Knob grip", x, y, Z, [(0.20 * h, 0.735 * R, 0), (0.25 * h, 0.735 * R, 1),
                                     (0.86 * h, 0.70 * R, 1), (0.90 * h, 0.695 * R, 0)],
              black, flutes=40, depth=0.045, seg=480)
        lathe("Knob collar", x, y, Z, [(0.89 * h, 0.70 * R, 0), (0.95 * h, 0.70 * R, 0),
                                       (0.995 * h, 0.655 * R, 0), (1.0 * h, 0.60 * R, 0)], copper)
        lathe("Knob cap", x, y, Z, [(0.99 * h, 0.61 * R, 0), (1.012 * h, 0.585 * R, 0),
                                    (1.008 * h, 0.40 * R, 0), (1.004 * h, 0.02 * R, 0)], captop)

    def window(q):
        x0, y0, x1, y1 = q
        slab("Well", x0 - 2, y0 - 2, x1 + 2, y1 + 2, Z + 0.004, 0.02, slot, 0)
        slab("Glass", x0, y0, x1, y1, Z + 0.012, 0.02, glass, 0)
        w = 4
        for a in ((x0 - w, y0 - w, x1 + w, y0), (x0 - w, y1, x1 + w, y1 + w),
                  (x0 - w, y0 - w, x0, y1 + w), (x1, y0 - w, x1 + w, y1 + w)):
            slab("Rim", *a, Z + 0.045, 0.06, rim, 0.014, 3)

    def lamp_window(glass_box):
        x0, y0, x1, y1 = glass_box
        slab("Window well", x0 - 3, y0 - 3, x1 + 3, y1 + 3, Z + 0.004, 0.02, slot, 0)
        slab("Window glass", x0, y0, x1, y1, Z + 0.016, 0.02, lens, 0)
        w = 9
        for a in ((x0 - w, y0 - w, x1 + w, y0), (x0 - w, y1, x1 + w, y1 + w),
                  (x0 - w, y0 - w, x0, y1 + w), (x1, y0 - w, x1 + w, y1 + w)):
            slab("Window frame", *a, Z + 0.075, 0.09, bezel, 0.02, 4)
        for sx, sy in ((x0 - w / 2, y0 - w / 2), (x1 + w / 2, y0 - w / 2),
                       (x0 - w / 2, y1 + w / 2), (x1 + w / 2, y1 + w / 2)):
            lathe("Frame pin", wx(sx), wy(sy, Z + 0.075), Z + 0.075,
                  [(0, 0.03, 0), (0.012, 0.03, 0), (0.02, 0.018, 0), (0.02, 0.002, 0)], screw_m, seg=32)

    def screw(px, py, r=0.075):
        x, y = wx(px), wy(py, Z)
        lathe("Screw", x, y, Z, [(0, r, 0), (0.02, r, 0), (0.035, 0.8 * r, 0),
                                 (0.04, 0.5 * r, 0), (0.04, 0.01, 0)], screw_m, seg=48)
        box("Screw slot", (x, y, Z + 0.04), (1.5 * r, 0.22 * r, 0.02), slot, 0)

    def area(name, loc, power, color, size, height, aim=(0, 0, 0.3)):
        bpy.ops.object.light_add(type="AREA", location=loc)
        o = bpy.context.object
        o.name = name
        o.rotation_euler = (Vector(aim) - o.location).to_track_quat("-Z", "Y").to_euler()
        o.data.energy, o.data.color = power, color
        o.data.shape = "RECTANGLE"
        o.data.size, o.data.size_y = size, height

    slug = G.plate_slug(page)
    slab("Chassis", -120, -120, G.W + 120, G.H + 160, 0.10, 0.4, base, 0)
    panel_m = grain(projected(material("Panel", PANEL, 0.0, 0.48, 0.0, 0.28),
                              "print_%s.png" % slug, 0, 0, G.W, G.H, Z, top_only=PANEL),
                    340.0, 0.05)
    slab("Panel", G.CHEEK - 2, -60, G.W - G.CHEEK + 2, G.H + 90, Z, 0.30, panel_m, 0.02, 3)
    wood = charred_cedar()
    slab("Cheek L", -80, -90, G.CHEEK, G.H + 140, Z + 0.34, 0.9, wood, 0.06, 8)
    slab("Cheek R", G.W - G.CHEEK, -90, G.W + 80, G.H + 140, Z + 0.34, 0.9, wood, 0.06, 8)
    for _, cell in G.cells(page, PMAP):
        p = G.parts(cell)
        knob(*p["knob"])
        window(p["window"])
    if page == "LAVA":
        lamp_window(G.LAMP_GLASS)
    if page == "SEQ":
        lamp_window(G.SEQ_GLASS)
    screw(50, G.HEADER_Y)
    screw(G.W - 50, G.HEADER_Y)

    # Studio lighting tuned to bring out volcanic copper highlights and basalt micro-grain
    area("Key softbox", (-8, 6, 15), 1180, (1.0, 0.96, 0.92), 9, 6)
    area("Front fill", (2, -12, 9), 430, (1.0, 0.98, 0.95), 14, 4)
    area("Right edge", (12, 2, 7), 410, (0.95, 0.86, 0.82), 4, 8)
    area("Back strip", (0, 10, 7), 360, (1.0, 0.90, 0.80), 13, 1.2)

    bpy.ops.object.camera_add(location=(0, -ST * 40, CT * 40), rotation=(T, 0, 0))
    cam = bpy.context.object
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = G.W / G.PPU
    cam.data.clip_end = 500
    scene.camera = cam

    (OUT / "pointer.json").write_text(json.dumps(dict(
        dy=round(-KH * 1.008 * ST * G.PPU, 2),
        rx=round(R * G.CAP * G.PPU, 2),
        ry=round(R * G.CAP * CT * G.PPU, 2),
    ), indent=1) + "\n")
    scene.render.filepath = str(OUT / (("draft_%s.png" if DRAFT else "plate_%s.png") % slug))
    bpy.ops.render.render(write_still=True)


for target in TARGETS:
    print("== Rendering plate:", target, flush=True)
    render_one(target)
