"""Ashen Forest Crossing kit v01: two pieces built for the long ash road (the user, 2026-11-27: "can you do an upgrade on the
ashen forest crossing ... you can create a few new 3D").

  road-gate        the brigands' toll bar across the cart road: two trestles of crossed logs carrying one long bar
  lookout          the brigands' lookout: a plank deck on four splayed logs, a rail and a ladder

A charcoal kiln and a burnt fallen trunk were built with them and left out at the user's word, the same day ("esses dois do meio
eu nao vou querer"): not to be made again.

Headless: blender.exe -b -P tools/scripts/models/create_ashen_crossing_kit_v01.py
1 unit = one hex radius (a human is 2.65 units); every piece stands on z = 0, centred on the origin, inside one hex.
Textures: the ones already in content/textures (see the three paths below). The user's own textures (docs/ASHEN_CROSSING_PROMPTS.md)
take their place here when they arrive: change the path, run again with a new version name.
Writes content/models/ashen/<name>-v01.glb and .blend, build/models-tmp/ashen/manifest.json and one preview picture.
"""
from pathlib import Path
import json
import math
import random
import bmesh
import bpy
from mathutils import Matrix, Vector, noise

ROOT = Path(__file__).resolve().parents[3]
VERSION = "v01"
OUT = ROOT / "content" / "models" / "ashen"
TMP = ROOT / "build" / "models-tmp" / "ashen"
PREVIEW = ROOT / "work" / f"ashen-crossing-kit-{VERSION}-preview.png"
TEX = ROOT / "content" / "textures"
BARK = TEX / "polyhaven" / "bark_brown_02"
WOOD = TEX / "ambientcg" / "wood-060"
PLANKS = TEX / "ambientcg" / "planks-037a"
TEXTURE_SIZE = 1024
TMP.mkdir(parents=True, exist_ok=True)
OUT.mkdir(parents=True, exist_ok=True)
(ROOT / "work").mkdir(exist_ok=True)
bpy.context.preferences.filepaths.save_version = 0

BARK_M, CUT_M, PLANK_M = 0, 1, 2


def reset_scene():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for block in (bpy.data.cameras, bpy.data.lights, bpy.data.meshes):
        for item in list(block):
            block.remove(item)


def image(path, colour):
    small = TMP / (Path(path).stem + f"-{TEXTURE_SIZE}.jpg")
    if not small.exists():
        src = bpy.data.images.load(str(path))
        src.scale(TEXTURE_SIZE, TEXTURE_SIZE)
        src.filepath_raw = str(small)
        src.file_format = "JPEG"
        src.save()
        bpy.data.images.remove(src)
    img = bpy.data.images.load(str(small), check_existing=True)
    img.colorspace_settings.name = "sRGB" if colour else "Non-Color"
    return img


def material(name, colour, normal, rough=None, arm=None, tint=(1, 1, 1)):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    shader = nodes.get("Principled BSDF")
    shader.inputs["Metallic"].default_value = 0.0
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = image(colour, True)
    mix = nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.blend_type = "MULTIPLY"
    mix.inputs["Factor"].default_value = 1.0
    mix.inputs["B"].default_value = (*tint, 1.0)
    links.new(tex.outputs["Color"], mix.inputs["A"])
    links.new(mix.outputs["Result"], shader.inputs["Base Color"])
    ntex = nodes.new("ShaderNodeTexImage")
    ntex.image = image(normal, False)
    nmap = nodes.new("ShaderNodeNormalMap")
    links.new(ntex.outputs["Color"], nmap.inputs["Color"])
    links.new(nmap.outputs["Normal"], shader.inputs["Normal"])
    rtex = nodes.new("ShaderNodeTexImage")
    rtex.image = image(arm or rough, False)
    if arm:
        sep = nodes.new("ShaderNodeSeparateColor")
        links.new(rtex.outputs["Color"], sep.inputs["Color"])
        links.new(sep.outputs["Green"], shader.inputs["Roughness"])
    else:
        links.new(rtex.outputs["Color"], shader.inputs["Roughness"])
    return mat


def materials():
    """The three surfaces of the kit, in slot order (BARK_M, CUT_M, PLANK_M)."""
    return [
        material("Ashen charred bark | Poly Haven bark_brown_02", BARK / "bark_brown_02_diff_2k.jpg",
                 BARK / "bark_brown_02_nor_gl_2k.jpg", arm=BARK / "bark_brown_02_arm_2k.jpg", tint=(0.42, 0.39, 0.38)),
        material("Ashen cut wood | ambientCG Wood060", WOOD / "wood-060_color_2k.jpg", WOOD / "wood-060_normalgl_2k.jpg",
                 rough=WOOD / "wood-060_roughness_2k.jpg", tint=(0.50, 0.46, 0.42)),
        material("Ashen grey planks | ambientCG Planks037A", PLANKS / "planks-037a_color_2k.jpg",
                 PLANKS / "planks-037a_normalgl_2k.jpg", rough=PLANKS / "planks-037a_roughness_2k.jpg", tint=(0.62, 0.60, 0.58)),
    ]


def log(bm, uv, start, end, radius, sharp_end=False, sides=10, seed=0.0, taper=0.9, crook=0.55, mat=BARK_M, cut=CUT_M, tip=3.2,
        flare=0.0):
    """A slightly crooked bark log from start to end; a sharp end is a carved or broken point (the cut surface).
    flare widens the start into a root flare."""
    start, end = Vector(start), Vector(end)
    axis = end - start
    length = axis.length
    z = axis.normalized()
    x = z.orthogonal().normalized()
    y = z.cross(x)
    tip = min(length * 0.35, radius * tip)
    body_to = length - tip if sharp_end else length
    steps = max(3, int(body_to / 0.3))
    stations = [body_to * i / steps for i in range(steps + 1)]
    if sharp_end:
        stations.append(length)
    rings = []
    for t in stations:
        pointed = sharp_end and t == length
        r = radius * (1.0 - (1.0 - taper) * t / length) * (1.0 + flare * math.exp(-t / (radius * 1.2)))
        bend = Vector((noise.noise(Vector((seed, t * 0.9, 0.0))), noise.noise(Vector((seed + 7.3, t * 0.9, 1.0))), 0.0)) * radius * crook
        centre = start + z * t + x * bend.x + y * bend.y
        ring = []
        for s in range(sides):
            a = 2 * math.pi * s / sides
            wobble = 1.0 + 0.12 * noise.noise(Vector((seed + math.cos(a) * 1.7, seed + math.sin(a) * 1.7, t * 2.3)))
            rr = radius * 0.12 if pointed else r * wobble * (1.0 + (0.35 * flare * math.cos(a * 4 + seed) * math.exp(-t / radius)))
            ring.append(bm.verts.new(centre + (x * math.cos(a) + y * math.sin(a)) * rr))
        rings.append((t, ring, pointed))
    girth = 2 * math.pi * radius
    for i in range(len(rings) - 1):
        (t0, r0, p0), (t1, r1, p1) = rings[i], rings[i + 1]
        broken = p0 or p1
        for s in range(sides):
            n = (s + 1) % sides
            face = bm.faces.new((r0[s], r0[n], r1[n], r1[s]))
            face.material_index = cut if broken else mat
            face.smooth = not broken
            u0, u1 = s / sides * girth, (s + 1) / sides * girth
            for loop, co in zip(face.loops, ((u0, t0), (u1, t0), (u1, t1), (u0, t1))):
                loop[uv].uv = (co[0] * 0.5 + seed * 0.37, co[1] * 0.5 + seed * 0.61)
    for t, ring, pointed in (rings[0], rings[-1]):
        order = ring if t != 0.0 else list(reversed(ring))
        cap = bm.faces.new(order)
        cap.material_index = cut
        centre = sum((v.co for v in ring), Vector()) / sides
        for loop in cap.loops:
            d = loop.vert.co - centre
            loop[uv].uv = (0.5 + d.dot(x) / (radius * 3.0), 0.5 + d.dot(y) / (radius * 3.0))


def plank(bm, uv, centre, size, rot=None, mat=PLANK_M, seed=0.0):
    """A sawn board: a box of size (x, y, z) about centre, turned by rot (a Matrix)."""
    rot = rot or Matrix.Identity(3)
    hx, hy, hz = size[0] / 2, size[1] / 2, size[2] / 2
    corners = [Vector((sx * hx, sy * hy, sz * hz)) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
    verts = [bm.verts.new(Vector(centre) + rot @ c) for c in corners]
    # corner index = 4 * (x > 0) + 2 * (y > 0) + (z > 0); faces wound outward, each with the two box axes it spans
    faces = [((0, 1, 3, 2), 1, 2), ((4, 6, 7, 5), 1, 2), ((0, 4, 5, 1), 0, 2), ((2, 3, 7, 6), 0, 2), ((0, 2, 6, 4), 0, 1), ((1, 5, 7, 3), 0, 1)]
    for idx, a, b in faces:
        face = bm.faces.new([verts[i] for i in idx])
        face.material_index = mat
        for loop, i in zip(face.loops, idx):
            c = corners[i]
            u, v = (c[a], c[b]) if size[a] >= size[b] else (c[b], c[a])  # the grain runs along the board
            loop[uv].uv = (u * 0.6 + seed * 0.31, v * 0.6 + seed * 0.17)


def trestle(bm, uv, tx, lean, top, seed, r=0.085):
    """Two crossed logs with burnt points, the fork a bar rests in."""
    log(bm, uv, (tx - 0.08, -lean, 0.0), (tx - 0.08, lean * 0.8, top), r, sharp_end=True, seed=seed)
    log(bm, uv, (tx + 0.08, lean, 0.0), (tx + 0.08, -lean * 0.8, top - 0.06), r * 0.96, sharp_end=True, seed=seed + 1.0)


# --- the two pieces ---------------------------------------------------------------------------------------------------------------
def road_gate(bm, uv, rng):
    half = math.sqrt(3) / 2 + 0.03  # just past the hex's half width: gates side by side close the whole road
    cross_z = 1.02
    for i, tx in enumerate((-0.66, 0.64)):
        trestle(bm, uv, tx, 0.55, 1.62, 3.0 + 2 * i)
    # the bar, lying in the two forks; its butt end is thicker and overhangs (the hand's end)
    log(bm, uv, (-half, 0.0, cross_z + 0.10), (half, 0.02, cross_z + 0.16), 0.105, seed=1.0, taper=0.80, crook=0.35)
    # a lighter rail under it, knee high, so nothing crawls through
    log(bm, uv, (-half + 0.06, 0.06, 0.42), (half - 0.05, 0.04, 0.46), 0.06, seed=2.0, taper=0.92)
    # the toll board hanging from the bar, askew, and a short plank nailed across each trestle
    tilt = Matrix.Rotation(math.radians(-7), 3, "Y")
    plank(bm, uv, (0.02, 0.13, cross_z - 0.22), (0.62, 0.035, 0.34), tilt, seed=4.0)
    plank(bm, uv, (-0.26, 0.11, cross_z - 0.02), (0.03, 0.03, 0.16), mat=CUT_M)
    plank(bm, uv, (0.30, 0.11, cross_z - 0.05), (0.03, 0.03, 0.16), mat=CUT_M)
    for tx in (-0.66, 0.64):
        plank(bm, uv, (tx, 0.0, 0.62), (0.07, 0.86, 0.11), seed=tx)
    return None


def lookout(bm, uv, rng):
    deck_z, half = 2.05, 0.60
    # four legs, splayed, their tops through the deck's corners
    for i, (sx, sy) in enumerate(((-1, -1), (1, -1), (1, 1), (-1, 1))):
        foot = (sx * (half + 0.20), sy * (half + 0.20), 0.0)
        head = (sx * (half - 0.05), sy * (half - 0.05), deck_z + 0.78 if sy > 0 or sx < 0 else deck_z + 0.10)
        log(bm, uv, foot, head, 0.085, seed=80.0 + i, taper=0.82, crook=0.3)
    # cross braces on three sides (the fourth is the ladder's)
    for i, (p, q) in enumerate((((-0.78, -0.78), (0.62, -0.60)), ((0.78, -0.78), (0.60, 0.62)), ((-0.78, 0.78), (-0.60, -0.62)))):
        log(bm, uv, (p[0], p[1], 0.30), (q[0], q[1], deck_z - 0.22), 0.05, sides=7, seed=90.0 + i, taper=0.95, crook=0.2)
    # two bearers and the deck's boards across them, uneven lengths, one missing
    for sy in (-1, 1):
        log(bm, uv, (-half - 0.12, sy * (half - 0.08), deck_z - 0.09), (half + 0.12, sy * (half - 0.08), deck_z - 0.08), 0.06, sides=8,
            seed=95.0 + sy, taper=0.96, crook=0.15)
    boards = 8
    for i in range(boards):
        if i == 5:
            continue
        x = -half + (i + 0.5) * (2 * half / boards)
        over = rng.uniform(0.04, 0.16)
        turn = Matrix.Rotation(math.radians(rng.uniform(-2.5, 2.5)), 3, "Z")
        plank(bm, uv, (x, rng.uniform(-0.03, 0.03), deck_z), (2 * half / boards - 0.012, 2 * half + over, 0.045), turn, seed=float(i))
    # the rail on the back and the left side, at the tall legs
    log(bm, uv, (-half - 0.02, half - 0.05, deck_z + 0.66), (half + 0.02, half - 0.05, deck_z + 0.62), 0.045, sides=7, seed=101.0, taper=0.95)
    log(bm, uv, (-half + 0.05, -half - 0.02, deck_z + 0.10), (-half + 0.05, half + 0.02, deck_z + 0.64), 0.045, sides=7, seed=102.0, taper=0.95)
    # the ladder on the front right, leaning on the deck's edge
    foot_y, top = -half - 0.52, deck_z + 0.42
    for sx in (0.14, 0.50):
        log(bm, uv, (sx, foot_y, 0.0), (sx, -half + 0.02, top), 0.038, sides=7, seed=110.0 + sx, taper=0.95, crook=0.15)
    for k in range(7):
        t = (k + 0.7) / 7.6
        y, zz = foot_y + (-half + 0.02 - foot_y) * t, top * t
        log(bm, uv, (0.10, y, zz), (0.54, y, zz + 0.01), 0.024, sides=6, seed=120.0 + k, taper=0.97, crook=0.1)
    return None


PIECES = [
    ("road-gate", "Cancela de salteadores 3D", road_gate, True),
    ("lookout", "Posto de vigia de salteadores 3D", lookout, True),
]


def build(key, maker, mats):
    rng = random.Random(hash(key) & 0xFFFF if False else sum(map(ord, key)))
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    fire = maker(bm, uv, rng)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    bm.normal_update()
    name = f"ashen-{key}-{VERSION}"
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    for mat in mats:
        mesh.materials.append(mat)
    return obj, fire


def point(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()


def render(objs):
    """Both in a row on a pale ash floor, each with a person-high post beside it for scale."""
    extras = []
    for i, obj in enumerate(objs):
        obj.location.x = (i - (len(objs) - 1) / 2) * 2.6
        bpy.ops.mesh.primitive_cylinder_add(radius=0.04, depth=2.65, location=(obj.location.x + 1.15, -0.2, 1.325))
        extras.append(bpy.context.object)
    bpy.ops.mesh.primitive_plane_add(size=80, location=(0, 0, 0))
    floor = bpy.context.object
    fmat = bpy.data.materials.new("Preview ash floor")
    fmat.diffuse_color = (0.42, 0.41, 0.40, 1)
    fmat.use_nodes = True
    fmat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.42, 0.41, 0.40, 1)
    floor.data.materials.append(fmat)
    extras.append(floor)
    scene = bpy.context.scene
    world = scene.world or bpy.data.worlds.new("Preview world")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.55, 0.56, 0.58, 1)
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.6
    bpy.ops.object.camera_add(location=(4.5, -11.0, 8.2))
    camera = bpy.context.object
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 8.4
    point(camera, (0, 0, 1.0))
    scene.camera = camera
    extras.append(camera)
    for location, power in (((-5, -6, 8), 2600), ((7, -4, 4), 800), ((0, 6, 4), 500)):
        bpy.ops.object.light_add(type="AREA", location=location)
        light = bpy.context.object
        light.data.energy = power
        light.data.size = 5.0
        point(light, (0, 0, 0.8))
        extras.append(light)
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 32
    scene.render.threads_mode = "FIXED"
    scene.render.threads = 4
    scene.render.resolution_x, scene.render.resolution_y = 1600, 800
    scene.render.image_settings.file_format = "PNG"
    scene.render.filepath = str(PREVIEW)
    bpy.ops.render.render(write_still=True)
    for extra in extras:
        bpy.data.objects.remove(extra)
    for obj in objs:
        obj.location.x = 0.0


reset_scene()
mats = materials()
manifest, built = {}, []
for key, title, maker, blocks in PIECES:
    obj, fire = build(key, maker, mats)
    built.append(obj)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    file = f"{key}-{VERSION}.glb"
    bpy.ops.export_scene.gltf(
        filepath=str(OUT / file), export_format="GLB", use_selection=True, export_apply=True, export_texcoords=True,
        export_normals=True, export_tangents=True, export_materials="EXPORT", export_image_format="JPEG", export_yup=True,
    )
    bounds = [Vector(c) for c in obj.bound_box]
    lo = [min(b[i] for b in bounds) for i in range(3)]
    hi = [max(b[i] for b in bounds) for i in range(3)]
    manifest[key] = {
        "name": title, "file": file, "blocks": blocks, "height": round(hi[2] - lo[2], 3), "width": round(max(hi[0] - lo[0], hi[1] - lo[1]), 3),
        "base": round(lo[2], 4), "centre": [round((lo[0] + hi[0]) / 2, 4), round((lo[1] + hi[1]) / 2, 4)],
        "triangles": len(obj.data.polygons), "fire": fire or [],
    }
    print(f"ASHEN {key}: x={hi[0] - lo[0]:.3f} y={hi[1] - lo[1]:.3f} z={hi[2] - lo[2]:.3f} base={lo[2]:.3f} triangles={len(obj.data.polygons)}")
(TMP / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
bpy.ops.file.pack_all()
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / f"ashen-crossing-kit-{VERSION}.blend"))
render(built)
print("ASHEN done", OUT, PREVIEW)
