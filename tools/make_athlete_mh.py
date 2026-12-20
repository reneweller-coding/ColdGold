"""Cold Gold's athlete from an exported MetaHuman (Unreal 5.8, G:/Tools/MetaHuman/export): the body and the head of
LOD 1 on one skeleton with the Quaternius bone names, standing in the animation libraries' T-pose, one mesh with one
texture (head and body side by side), a pair of eyes and a pair of brows of their own, ankle boots.

Runs in Blender 5.3 (CPU only), once for the man and once for the woman:

    blender --background --factory-startup --python tools/make_athlete_mh.py -- --name Athlet_EU --height 1.81
        --foot 0.086 --sole 0.0955 --pelvis 0.022 --out assets/models/athletes/Athlete_Male.glb
    blender --background --factory-startup --python tools/make_athlete_mh.py -- --name Athletin_EU --height 1.77
        --foot 0.071 --sole 0.0794 --pelvis 0.012 --out assets/models/athletes/Athlete_Female.glb

--name is the exported MetaHuman (export/NAME_body.fbx, NAME_face.fbx, textures_NAME/: tools/export_metahuman.py), the
height, the ankle height, the ankle-to-sole distance and the pelvis under the hips those of the Quaternius bodies the sports' postures were made for
(docs/KOERPER.md).

The MetaHuman's own work (rig, textures) is Epic's; the licence since June 2025 allows other engines.
"""
import argparse
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

EXPORT = "G:/Tools/MetaHuman/export"
GAME = "G:/Tools/Games/SkiJump"
TPOSE = GAME + "/assets/models/quaternius/anim_library2.glb"
HEIGHT, FOOT = 1.81, 0.086          # the Quaternius male's crown and ankle heights (m)
BOOT_TOP, BOOT_THICK = 0.16, 0.011   # the ankle boots: the shell of everything under 16 cm, 11 mm out

KEEP = ["pelvis", "spine_01", "spine_02", "spine_03", "neck_01", "head"]
for s in "lr":
    KEEP += ["clavicle_" + s, "upperarm_" + s, "lowerarm_" + s, "hand_" + s, "thigh_" + s, "calf_" + s, "foot_" + s,
             "ball_" + s]
    for f in ("index", "middle", "ring", "pinky", "thumb"):
        KEEP += ["%s_0%d_%s" % (f, i, s) for i in (1, 2, 3)]
KEEP = set(KEEP)

# Each bone and the joint it points at (as in the animation library) for the T-pose.
POINTS = {"pelvis": "spine_01", "spine_01": "spine_02", "spine_02": "spine_03", "spine_03": "neck_01", "neck_01": "Head"}
for s in "lr":
    POINTS.update({"clavicle_" + s: "upperarm_" + s, "upperarm_" + s: "lowerarm_" + s, "lowerarm_" + s: "hand_" + s,
                   "hand_" + s: "middle_01_" + s, "thigh_" + s: "calf_" + s, "calf_" + s: "foot_" + s,
                   "foot_" + s: "ball_" + s})
    for f in ("index", "middle", "ring", "pinky", "thumb"):
        POINTS.update({"%s_01_%s" % (f, s): "%s_02_%s" % (f, s), "%s_02_%s" % (f, s): "%s_03_%s" % (f, s)})


def select_only(objs):
    for o in bpy.context.selected_objects:
        o.select_set(False)
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]


def joints(arm):
    return {pb.name: arm.matrix_world @ pb.head for pb in arm.pose.bones}


def basis(j):
    up = (j["Head"] - j["pelvis"]).normalized()
    side = (j["thigh_l"] - j["thigh_r"]).normalized()
    fwd = side.cross(up).normalized()
    side = up.cross(fwd).normalized()
    return Matrix((side, up, fwd)).transposed()


def library_tpose():
    before = set(bpy.data.objects)
    actions_before = set(bpy.data.actions)
    bpy.ops.import_scene.gltf(filepath=TPOSE)
    new = [o for o in bpy.data.objects if o not in before]
    arm = next(o for o in new if o.type == "ARMATURE")
    act = next(a for a in bpy.data.actions if a not in actions_before and a.name.startswith("A_TPose"))
    arm.animation_data.action = act
    if hasattr(arm.animation_data, "action_slot") and act.slots:
        arm.animation_data.action_slot = act.slots[0]
    bpy.context.scene.frame_set(int(act.frame_range[0]))
    bpy.context.view_layer.update()
    j = joints(arm)
    for o in new:
        bpy.data.objects.remove(o, do_unlink=True)
    for a in list(bpy.data.actions):
        if a not in actions_before:
            bpy.data.actions.remove(a)
    return j


def import_fbx(name, who):
    """The armature and the mesh of LOD 1, both in world metres with no transform and no parent (the importer hangs
    them under an empty scaled by 0.01 and keeps centimetres in the bones and points)."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath="%s/%s_%s.fbx" % (EXPORT, who, name), global_scale=1.0, use_anim=False)
    new = [o for o in bpy.data.objects if o not in before]
    arm = next(o for o in new if o.type == "ARMATURE")
    lod1 = next(o for o in new if o.type == "MESH" and o.name.endswith("LOD1"))
    bpy.context.view_layer.update()
    for o in (arm, lod1):
        world = o.matrix_world.copy()
        o.parent = None
        o.matrix_world = world
    for o in new:
        if o is not arm and o is not lod1:
            bpy.data.objects.remove(o, do_unlink=True)
    bpy.context.view_layer.update()
    lod1.data.transform(lod1.matrix_world)
    lod1.matrix_world = Matrix.Identity(4)
    select_only([arm])
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    print("IMPORT", name, "armature scale", tuple(round(x, 4) for x in arm.matrix_world.to_scale()),
          "mesh world z", round(min(v.co.z for v in lod1.data.vertices), 3), round(max(v.co.z for v in lod1.data.vertices), 3))
    return arm, lod1


def remap_weights(obj, arm):
    """Every vertex group goes to the nearest bone of KEEP above it (a twist bone to its limb, a facial joint to the
    head, spine_05 to spine_03), the weights added up and normalised."""
    bones = arm.data.bones
    target = {}
    for vg in obj.vertex_groups:
        b = bones.get(vg.name)
        while b is not None and b.name not in KEEP:
            b = b.parent
        target[vg.index] = b.name if b else None
    me = obj.data
    per_vertex = []
    for v in me.vertices:
        d = {}
        for g in v.groups:
            t = target.get(g.group)
            if t:
                d[t] = d.get(t, 0.0) + g.weight
        per_vertex.append(d)
    obj.vertex_groups.clear()
    groups = {}
    for d in per_vertex:
        for t in d:
            if t not in groups:
                groups[t] = obj.vertex_groups.new(name="Head" if t == "head" else t)
    for vi, d in enumerate(per_vertex):
        total = sum(d.values())
        if total <= 0:
            continue
        for t, w in d.items():
            groups[t].add([vi], w / total, "REPLACE")


def prune_armature(arm):
    """Only the bones of KEEP (each under the nearest of them above it), a root bone over the pelvis, the head
    renamed Head as in the libraries."""
    select_only([arm])
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm.data.edit_bones
    for b in list(eb):
        if b.name not in KEEP:
            continue
        p = b.parent
        while p is not None and p.name not in KEEP:
            p = p.parent
        b.use_connect = False
        b.parent = p
    for b in list(eb):
        if b.name not in KEEP:
            eb.remove(b)
    root = eb.new("root")
    root.head = Vector((0, 0, 0))
    root.tail = Vector((0, 0, 0.1))
    eb["pelvis"].parent = root
    eb["head"].name = "Head"
    bpy.ops.object.mode_set(mode="OBJECT")
    print("ARMATURE bones", len(arm.data.bones))


def extract(obj, keep_material_slots, name):
    """A copy of the object with only the polygons of those material slots."""
    dup = obj.copy()
    dup.data = obj.data.copy()
    dup.name = name
    bpy.context.collection.objects.link(dup)
    bm = bmesh.new()
    bm.from_mesh(dup.data)
    bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index not in keep_material_slots], context="FACES")
    bm.to_mesh(dup.data)
    bm.free()
    return dup


def drop_loose(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()


def smooth01(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def make_image(name, arr):
    """An image from a (h, w, 4) float array (rows from the top)."""
    h, w = arr.shape[0], arr.shape[1]
    img = bpy.data.images.new(name, w, h, alpha=True)
    img.pixels.foreach_set(np.flipud(arr).astype(np.float32).ravel())
    img.pack()
    img.update()
    return img


def load_scaled(path, size, name):
    img = bpy.data.images.load(path)
    img.scale(size[0], size[1])
    px = np.empty(len(img.pixels), dtype=np.float32)
    img.pixels.foreach_get(px)
    arr = px.reshape(size[1], size[0], 4)   # rows from the bottom
    bpy.data.images.remove(img)
    return arr


def material_with(name, img, alpha=False):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    bsdf = nt.nodes["Principled BSDF"]
    tex = nt.nodes.new("ShaderNodeTexImage")
    tex.image = img
    nt.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
    if alpha:
        nt.links.new(tex.outputs["Alpha"], bsdf.inputs["Alpha"])
        try:
            m.blend_method = "BLEND"
        except Exception:
            m.surface_render_method = "BLENDED"
    bsdf.inputs["Roughness"].default_value = 0.7
    return m


def set_material(obj, mat):
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    for p in obj.data.polygons:
        p.material_index = 0


def remap_uv(obj, fn):
    uv = obj.data.uv_layers[0]
    for d in uv.data:
        d.uv = fn(d.uv)


def eye_texture():
    n = 256
    yy, xx = np.mgrid[0:n, 0:n].astype(np.float32)
    r = np.hypot(xx - n / 2 + 0.5, yy - n / 2 + 0.5) / (n / 2)   # 0 centre .. 1 the circle's edge
    arr = np.zeros((n, n, 4), np.float32)
    sclera = np.array([0.90, 0.88, 0.85])
    iris_in, iris_out = np.array([0.30, 0.18, 0.09]), np.array([0.12, 0.07, 0.04])
    arr[..., :3] = sclera
    iris = smooth01_np((0.49 - r) / 0.02)
    ring = np.clip((r - 0.30) / 0.19, 0, 1)[..., None]
    col = iris_in * (1 - ring) + iris_out * ring
    arr[..., :3] = arr[..., :3] * (1 - iris[..., None]) + col * iris[..., None]
    pupil = smooth01_np((0.17 - r) / 0.02)
    arr[..., :3] = arr[..., :3] * (1 - pupil[..., None]) + np.array([0.01, 0.01, 0.01]) * pupil[..., None]
    arr[..., 3] = 1.0
    return arr


def smooth01_np(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


def brow_curve(ax):
    """The brow's middle line and half thickness at a distance ax (m) from the face's middle: above the eye's centre
    height, rising to the arch and falling away to the thin outer end."""
    t = (ax - 0.010) / 0.052
    mid = 0.021 + 0.011 * math.sin(math.pi * min(max(t, 0.0), 1.0) * 0.85) - 0.004 * t * t
    half = 0.0058 * (1 - 0.65 * t) + 0.0012 if t < 1.0 else 0.0012
    return mid, half


def brow_texture():
    w, h = 256, 96   # u: 0.008 .. 0.062 m from the middle, v: 0.006 .. 0.050 m over the eye's centre
    arr = np.zeros((h, w, 4), np.float32)
    rng = np.random.default_rng(5)
    noise = 0.55 + 0.45 * rng.random((h, w)).astype(np.float32)
    for x in range(w):
        ax = 0.008 + 0.054 * (x + 0.5) / w
        mid, half = brow_curve(ax)
        for y in range(h):
            z = 0.006 + 0.044 * (h - 1 - y + 0.5) / h   # rows from the top
            d = abs(z - mid)
            a = 1.0 - smooth01((d - half * 0.6) / (half * 0.6 + 1e-6)) if half > 0 else 0.0
            # fades in at the inner end and out at the outer
            a *= smooth01((ax - 0.008) / 0.006) * smooth01((0.062 - ax) / 0.010)
            arr[y, x, 3] = a * 0.92
    arr[..., :3] = noise[..., None] * 0.75
    return arr


def build_eyes(face, arm):
    """Both eyeballs (a UV sphere each, the iris to the front, -Y) where the MetaHuman's are."""
    mw = face.matrix_world
    centres, radii = [], []
    for slot in (2, 3):
        pts = [mw @ face.data.vertices[v].co for p in face.data.polygons if p.material_index == slot for v in p.vertices]
        lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
        hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
        centres.append((lo + hi) / 2)
        radii.append(min(hi - lo) / 2)
    r = sum(radii) / 2 * 0.97
    print("EYES centres", [tuple(round(c, 4) for c in c) for c in centres], "radius", round(r, 4))
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("DiffuseUV")
    deform = bm.verts.layers.deform.verify()
    for c in centres:
        ret = bmesh.ops.create_uvsphere(bm, u_segments=16, v_segments=12, radius=r)
        verts = [v for v in ret["verts"]]
        bmesh.ops.translate(bm, vec=c, verts=verts)
        for v in verts:
            pass
    bm.faces.ensure_lookup_table()
    for f in bm.faces:
        c = centres[0] if f.calc_center_median().x > 0 else centres[1]
        for loop in f.loops:
            p = loop.vert.co - c
            loop[uv].uv = (0.5 + p.x / (2 * r), 0.5 + p.z / (2 * r))
    me = bpy.data.meshes.new("eyes")
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new("eyes", me)
    bpy.context.collection.objects.link(obj)
    vg = obj.vertex_groups.new(name="Head")
    vg.add(list(range(len(me.vertices))), 1.0, "REPLACE")
    return obj, centres, r


def build_brows(head, centres):
    """The brows: the skin's polygons in the brow band copied 0.7 mm out, mapped flat to a texture with the brow's shape."""
    mw = head.matrix_world
    bm = bmesh.new()
    bm.from_mesh(head.data)
    bm.faces.ensure_lookup_table()
    sel = []
    for f in bm.faces:
        c = mw @ f.calc_center_median()
        e = centres[0] if c.x > 0 else centres[1]   # (the left eye has x > 0)
        ax, dz = abs(c.x), c.z - e.z
        if 0.004 < ax < 0.066 and 0.004 < dz < 0.052 and c.y < e.y + 0.02:
            mid, half = brow_curve(min(ax, 0.062))
            if abs(dz - mid) < half * 2.2 + 0.003:
                sel.append(f)
    ret = bmesh.ops.duplicate(bm, geom=sel)
    dup_faces = [g for g in ret["geom"] if isinstance(g, bmesh.types.BMFace)]
    dup_verts = [g for g in ret["geom"] if isinstance(g, bmesh.types.BMVert)]
    keep = set(dup_faces)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f not in keep], context="FACES_ONLY")
    bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context="VERTS")
    bm.normal_update()
    uv = bm.loops.layers.uv.verify()
    for v in bm.verts:
        v.co += v.normal * 0.0007
    for f in bm.faces:
        for loop in f.loops:
            p = mw @ loop.vert.co
            ax = abs(p.x)
            e = centres[0] if p.x > 0 else centres[1]
            loop[uv].uv = ((ax - 0.008) / 0.054, (p.z - e.z - 0.006) / 0.044)
    me = bpy.data.meshes.new("brows")
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new("brows", me)
    bpy.context.collection.objects.link(obj)
    # (the groups: copied from the head, the same names)
    for vg in head.vertex_groups:
        obj.vertex_groups.new(name=vg.name)
    return obj, len(sel)


def copy_weights_by_position(src, dst):
    """The brows take their vertices' weights from the nearest vertex of the head mesh."""
    from mathutils.kdtree import KDTree
    tree = KDTree(len(src.data.vertices))
    for i, v in enumerate(src.data.vertices):
        tree.insert(src.matrix_world @ v.co, i)
    tree.balance()
    names = {vg.index: vg.name for vg in src.vertex_groups}
    for v in dst.data.vertices:
        _, i, _ = tree.find(dst.matrix_world @ v.co)
        for g in src.data.vertices[i].groups:
            dst.vertex_groups[names[g.group]].add([v.index], g.weight, "REPLACE")


def add_boots(body):
    """Ankle boots: everything of the body under BOOT_TOP copied BOOT_THICK out along its normals."""
    bm = bmesh.new()
    bm.from_mesh(body.data)
    bm.faces.ensure_lookup_table()
    mw = body.matrix_world
    sel = [f for f in bm.faces if all((mw @ v.co).z < BOOT_TOP for v in f.verts)]
    ret = bmesh.ops.duplicate(bm, geom=sel)
    bm.normal_update()
    verts = [g for g in ret["geom"] if isinstance(g, bmesh.types.BMVert)]
    for v in verts:
        v.co += v.normal * BOOT_THICK
    bm.to_mesh(body.data)
    bm.free()
    print("BOOTS polygons", len(sel))


def pose_tpose(arm, lib):
    # Every bone along the library's T-pose as it stands, upright in the same world (both face the same way): measured
    # against the body's own posture instead (a MetaHuman stands with its head behind its pelvis), the whole rest pose
    # leaned 10 degrees back, and every clip and posture with it (the arms raised went back at the shoulders, the legs
    # forward).
    # The feet keep the way they stood, flat on their soles (the library's feet point 7 degrees further down: the toes
    # went through the snow).
    turn = Matrix.Identity(3)
    inv = arm.matrix_world.to_3x3().inverted()
    stood = joints(arm)
    order = []

    def walk(b):
        order.append(b.name)
        for c in b.children:
            walk(c)

    for b in arm.data.bones:
        if b.parent is None:
            walk(b)
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    for name in order:
        if name not in POINTS or name not in lib or POINTS[name] not in lib:
            continue
        pb = arm.pose.bones[name]
        j = joints(arm)
        if POINTS[name] not in j:
            continue
        have = inv @ (j[POINTS[name]] - j[name])
        if name.startswith("foot_"):
            want = inv @ (stood[POINTS[name]] - stood[name])
        else:
            want = inv @ (turn @ (lib[POINTS[name]] - lib[name]))
        if have.length < 1e-5 or want.length < 1e-5:
            continue
        q = have.normalized().rotation_difference(want.normalized())
        head = pb.head.copy()
        pb.matrix = Matrix.Translation(head) @ q.to_matrix().to_4x4() @ Matrix.Translation(-head) @ pb.matrix
        bpy.context.view_layer.update()


def palm_roll(arm):
    """The libraries' T-pose has the palms facing down: each forearm is turned about its own axis until its palm's
    normal (across the finger roots, along the hand) points down."""
    for s in "lr":
        for _ in range(2):
            j = joints(arm)
            across = (j["index_01_" + s] - j["pinky_01_" + s]).normalized()
            along = (j["middle_01_" + s] - j["hand_" + s]).normalized()
            palm = across.cross(along).normalized()
            if s == "l":
                palm = -palm
            axis = (j["hand_" + s] - j["lowerarm_" + s]).normalized()
            flat = palm - axis * palm.dot(axis)
            want = Vector((0, 0, -1))
            want = want - axis * want.dot(axis)
            if flat.length < 1e-4 or want.length < 1e-4:
                break
            ang = flat.angle(want)
            if flat.cross(want).dot(axis) < 0:
                ang = -ang
            pb = arm.pose.bones["lowerarm_" + s]
            head = pb.head.copy()
            rot = Matrix.Rotation(ang, 4, axis)
            pb.matrix = Matrix.Translation(head) @ rot @ Matrix.Translation(-head) @ pb.matrix
            bpy.context.view_layer.update()
        j = joints(arm)
        across = (j["index_01_" + s] - j["pinky_01_" + s]).normalized()
        along = (j["middle_01_" + s] - j["hand_" + s]).normalized()
        palm = across.cross(along).normalized()
        if s == "l":
            palm = -palm
        print("PALM", s, "z", round(palm.z, 2))


def bake_tpose(arm, meshes):
    for o in meshes:
        select_only([o])
        for m in list(o.modifiers):
            if m.type == "ARMATURE":
                bpy.ops.object.modifier_apply(modifier=m.name)
    select_only([arm])
    bpy.ops.object.mode_set(mode="POSE")
    bpy.ops.pose.select_all(action="SELECT")
    bpy.ops.pose.armature_apply(selected=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    for o in meshes:
        m = o.modifiers.new("Armature", "ARMATURE")
        m.object = arm
    arm.animation_data_create()
    act = bpy.data.actions.new("A_TPose")
    arm.animation_data.action = act
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
    for frame in (0, 1):
        for pb in arm.pose.bones:
            pb.keyframe_insert("rotation_quaternion", frame=frame)
            pb.keyframe_insert("location", frame=frame)


def scale_to(arm, meshes, crown_obj, height, foot):
    ankle = arm.data.bones["foot_l"].head_local.z
    zs = [(crown_obj.matrix_world @ v.co).z for v in crown_obj.data.vertices]
    f = (height - foot) / (max(zs) - ankle)
    print("SCALE crown over the ankle", round(max(zs) - ankle, 3), "->", round(height - foot, 3), "factor", round(f, 4))
    for o in meshes:
        mw = o.matrix_world.copy()
        o.parent = None
        o.matrix_world = mw
    for o in [arm] + meshes:
        o.scale = (f, f, f)
    select_only([arm] + meshes)
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    for o in [arm] + meshes:
        o.location.z += foot - ankle * f
    bpy.ops.object.transform_apply(location=True, rotation=False, scale=False)
    for o in meshes:
        o.parent = arm
        o.matrix_parent_inverse = arm.matrix_world.inverted()


def lower_head(arm, crown_obj, crown_over_pivot=0.21):
    crown = max((crown_obj.matrix_world @ v.co).z for v in crown_obj.data.vertices)
    select_only([arm])
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm.data.edit_bones
    d = eb["Head"].head.z - (crown - crown_over_pivot)
    eb["Head"].head.z -= d
    eb["Head"].tail.z -= d
    bpy.ops.object.mode_set(mode="OBJECT")
    print("HEAD pivot lowered by", round(d, 3), "to", round(crown - crown_over_pivot, 3))


def pelvis_to_hips(arm, below):
    """The pelvis joint where the Quaternius bodies have theirs, a little under the hip joints (2.2 cm in the male,
    1.2 cm in the female; the MetaHuman's is 1 cm above them). The sports stand the pelvis at a height over the snow:
    with it higher over the hips, the hips sank 3 cm, the knees bent 15 degrees more and swung aside with every turn
    of the hips (in a downhill turn, the knees pushed into it, far too far)."""
    select_only([arm])
    bpy.ops.object.mode_set(mode="EDIT")
    eb = arm.data.edit_bones
    hips = (eb["thigh_l"].head.z + eb["thigh_r"].head.z) / 2.0
    d = (hips - below) - eb["pelvis"].head.z
    eb["pelvis"].head.z += d
    eb["pelvis"].tail.z += d
    bpy.ops.object.mode_set(mode="OBJECT")
    print("PELVIS moved by", round(d, 3), "to", round(hips - below, 3), "under the hips at", round(hips, 3))


def clamp_soles(body, floor):
    """The soles level at a plane (the sports stand the ankle at a fixed height over the snow: the boots must not reach
    deeper than the Quaternius ones, 9.5 cm under the male's ankle and 7.9 cm under the female's)."""
    n = 0
    for v in body.data.vertices:
        if v.co.z < floor:
            v.co.z = floor
            n += 1
    print("SOLES clamped", n, "points to z", round(floor, 4))


def knee_weights(body, arm, centre=0.015, half=0.05):
    """The knees bend at their joints: each point of a knee hangs on the thigh and the shin by how far it lies along
    the thigh from the joint (the blend 10 cm long, its middle 1.5 cm above the joint, as on the Quaternius bodies).
    The MetaHuman's own weights blend over 18 cm, their middle 4 cm above the joint, made for its corrective knee
    bones, which the game does not have: without them a bent knee folded in and its cap slid down onto the shin."""
    mw = body.matrix_world
    names = [vg.name for vg in body.vertex_groups]
    n = 0
    for s in "lr":
        thigh, calf = body.vertex_groups["thigh_" + s], body.vertex_groups["calf_" + s]
        knee = arm.matrix_world @ arm.data.bones["calf_" + s].head_local
        hip = arm.matrix_world @ arm.data.bones["thigh_" + s].head_local
        up = (hip - knee).normalized()
        for v in body.data.vertices:
            p = mw @ v.co - knee
            t = p.dot(up)
            if abs(t) >= 0.16 or (p - up * t).length >= 0.12:
                continue
            w = {names[g.group]: g.weight for g in v.groups if g.weight > 0.0}
            total = sum(w.values())
            if total <= 0.0 or (w.get(thigh.name, 0.0) + w.get(calf.name, 0.0)) / total <= 0.98:
                continue
            x = min(max((t - (centre - half)) / (2.0 * half), 0.0), 1.0)
            k = x * x * (3.0 - 2.0 * x)
            for g in [g.group for g in v.groups]:
                body.vertex_groups[g].remove([v.index])
            thigh.add([v.index], k, "REPLACE")
            calf.add([v.index], 1.0 - k, "REPLACE")
            n += 1
    print("KNEES re-weighted", n, "points")


def report(arm, body):
    j = joints(arm)
    xs = [(body.matrix_world @ v.co) for v in body.data.vertices]
    print("MEASURE bounds x %.3f..%.3f  z %.3f..%.3f  y %.3f..%.3f" % (
        min(v.x for v in xs), max(v.x for v in xs), min(v.z for v in xs), max(v.z for v in xs), min(v.y for v in xs),
        max(v.y for v in xs)))
    for n in ("pelvis", "spine_01", "spine_03", "neck_01", "Head", "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l",
              "middle_01_l", "thigh_l", "calf_l", "foot_l", "ball_l"):
        if n in j:
            v = j[n]
            print("MEASURE %-12s x %.3f  height %.3f  fwd %.3f" % (n, v.x, v.z, -v.y))


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=GAME + "/assets/models/athletes/Athlete_Male.glb")
    ap.add_argument("--name", default="Athlet_EU", help="the exported MetaHuman (export/NAME_body.fbx, textures_NAME)")
    ap.add_argument("--height", type=float, default=HEIGHT)
    ap.add_argument("--foot", type=float, default=FOOT)
    ap.add_argument("--sole", type=float, default=0.0955, help="ankle to sole (m)")
    ap.add_argument("--pelvis", type=float, default=0.022, help="the pelvis joint under the hip joints (m)")
    a = ap.parse_args(argv)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    lib = library_tpose()
    arm, body = import_fbx("body", a.name)
    arm_face, face = import_fbx("face", a.name)
    arm.name = "Armature"
    remap_weights(body, arm)
    remap_weights(face, arm_face)
    prune_armature(arm)

    # The head's skin (material slot 0 of the face mesh), the eyes' places from its slots 2 and 3.
    head = extract(face, {0}, "head")
    eyes, centres, eye_r = build_eyes(face, arm)
    bpy.data.objects.remove(face, do_unlink=True)
    bpy.data.objects.remove(arm_face, do_unlink=True)
    drop_loose(head)
    brows, nsel = build_brows(head, centres)
    print("BROWS polygons", nsel)
    copy_weights_by_position(head, brows)

    # The body whole up to its own neck (it reaches under the head's, a suit's collar there; cut off at the collar, the
    # top of the shoulders beside the head's neck was torn open), the boots on its feet.
    drop_loose(body)
    add_boots(body)

    # One texture for head and body: the head's colours on the left half, the body's on the right.
    head_arr = load_scaled("%s/textures_%s/T_Head_LOD1_BC_VT.png" % (EXPORT, a.name), (1024, 1024), "head")
    body_arr = load_scaled("%s/textures_%s/T_Body_BC_VT.png" % (EXPORT, a.name), (1024, 1024), "body")
    atlas = np.zeros((1024, 2048, 4), np.float32)
    atlas[:, :1024] = head_arr
    atlas[:, 1024:] = body_arr
    atlas[..., 3] = 1.0
    atlas_img = bpy.data.images.new("athlete_skin", 2048, 1024, alpha=True)
    atlas_img.pixels.foreach_set(atlas.ravel())
    atlas_img.pack()
    mat = material_with("athlete_skin", atlas_img)
    remap_uv(head, lambda uv: (uv[0] * 0.5, uv[1]))
    remap_uv(body, lambda uv: (0.5 + uv[0] * 0.5, uv[1]))
    set_material(head, mat)
    set_material(body, mat)
    for o in (head, body):
        o.parent = arm
    select_only([body, head])
    bpy.ops.object.join()
    skin = bpy.context.view_layer.objects.active
    skin.name = "body"
    skin.data.name = "body"

    set_material(eyes, material_with("athlete_eyes", make_image("athlete_eyes", eye_texture())))
    set_material(brows, material_with("athlete_brows", make_image("athlete_brows", brow_texture()), alpha=True))

    meshes = [skin, eyes, brows]
    for o in meshes:
        o.parent = arm
        o.matrix_parent_inverse = arm.matrix_world.inverted()
        if not any(m.type == "ARMATURE" for m in o.modifiers):
            m = o.modifiers.new("Armature", "ARMATURE")
            m.object = arm
    for o in meshes:
        print("MESH", o.name, "verts", len(o.data.vertices), "tris", sum(len(p.vertices) - 2 for p in o.data.polygons))

    pose_tpose(arm, lib)
    palm_roll(arm)
    bake_tpose(arm, meshes)
    scale_to(arm, meshes, skin, a.height, a.foot)
    lower_head(arm, skin)
    pelvis_to_hips(arm, a.pelvis)
    clamp_soles(skin, a.foot - a.sole)
    knee_weights(skin, arm)
    report(arm, skin)
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    bpy.ops.export_scene.gltf(filepath=a.out, export_format="GLB", export_apply=True, export_skins=True,
                              export_animations=True, export_animation_mode="ACTIONS", export_yup=True,
                              export_image_format="AUTO", export_morph=False, export_anim_slide_to_zero=True)
    print("ATHLETE written", a.out, os.path.getsize(a.out))


main()
