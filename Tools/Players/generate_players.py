"""Generate individualized human football players, sportswear, hair, and PBR textures in Blender 5.3.

Run headless:
  "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b -P Tools/Players/generate_players.py
Optional args after `--`:
  --preview-only    Only generate textures + Davi/Luna + render inspection sheet
  --only 0,2        Only export specific roster indices
  --blend           Save an editable, packed Blender file for each athlete
  --skip-preview    Skip portrait and full-body renders
"""
import json
import math
import sys
from pathlib import Path

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree
from mathutils.kdtree import KDTree

ROOT = Path(__file__).resolve().parent
PROJECT_ROOT = ROOT.parent.parent
TEX_DIR = PROJECT_ROOT / "Tools" / "EditorMigration" / "Sources" / "Textures"
OUT_DIR = PROJECT_ROOT / "Tools" / "EditorMigration" / "Sources" / "Meshes" / "Players"
PREVIEW_DIR = PROJECT_ROOT / "Saved" / "PlayerPreviews"

TEX_DIR.mkdir(parents=True, exist_ok=True)
OUT_DIR.mkdir(parents=True, exist_ok=True)
PREVIEW_DIR.mkdir(parents=True, exist_ok=True)

MH_SCALE = 0.1076
MH_GROUND_Y = -8.1676


def mh_to_bl(v: Vector) -> Vector:
    return Vector((v.x * MH_SCALE, -v.z * MH_SCALE, (v.y - MH_GROUND_Y) * MH_SCALE))


def bl_to_mh(v: Vector) -> Vector:
    return Vector((v.x / MH_SCALE, v.z / MH_SCALE + MH_GROUND_Y, -v.y / MH_SCALE))


ROSTER_SPECS = [
    dict(
        id=0, name="Davi", female=False, height=1.00, shoulder=1.04, waist=0.98, hip=0.98, muscle=1.05,
        jaw_w=1.05, chin_len=0.05, nose_w=1.08, nose_h=0.02, cheek=0.04, brow=0.05, lips=1.10,
        eye_rgb=(0.045, 0.022, 0.010), hair_style="davi_curls", accessory=None, number=1,
    ),
    dict(
        id=1, name="Theo", female=False, height=1.01, shoulder=1.00, waist=0.95, hip=0.97, muscle=1.00,
        jaw_w=0.98, chin_len=0.08, nose_w=0.94, nose_h=0.07, cheek=0.02, brow=0.03, lips=0.95,
        eye_rgb=(0.04, 0.15, 0.34), hair_style="theo_sweep", accessory=None, number=2,
    ),
    dict(
        id=2, name="Luna", female=True, height=0.96, shoulder=0.90, waist=0.86, hip=1.04, muscle=0.92,
        jaw_w=0.89, chin_len=-0.04, nose_w=0.90, nose_h=0.03, cheek=0.07, brow=-0.03, lips=1.06,
        eye_rgb=(0.07, 0.035, 0.015), hair_style="luna_ponytail", accessory="headband", number=3,
    ),
    dict(
        id=3, name="Bento", female=False, height=1.02, shoulder=1.06, waist=1.00, hip=1.00, muscle=1.08,
        jaw_w=1.08, chin_len=0.06, nose_w=1.12, nose_h=0.00, cheek=0.03, brow=0.07, lips=1.12,
        eye_rgb=(0.09, 0.055, 0.018), hair_style="bento_mohawk", accessory=None, number=4,
    ),
    dict(
        id=4, name="Yumi", female=True, height=0.95, shoulder=0.88, waist=0.85, hip=1.00, muscle=0.90,
        jaw_w=0.86, chin_len=-0.05, nose_w=0.88, nose_h=0.01, cheek=0.08, brow=-0.04, lips=0.96,
        eye_rgb=(0.03, 0.018, 0.010), hair_style="yumi_bob", accessory="hairclips", number=5,
    ),
    dict(
        id=5, name="Ravi", female=False, height=0.99, shoulder=1.01, waist=0.94, hip=0.96, muscle=1.03,
        jaw_w=1.02, chin_len=0.04, nose_w=1.02, nose_h=0.08, cheek=0.01, brow=0.04, lips=1.02,
        eye_rgb=(0.04, 0.024, 0.012), hair_style="ravi_crop", accessory="visor", number=6,
    ),
    dict(
        id=6, name="Mel", female=True, height=0.97, shoulder=0.91, waist=0.87, hip=1.06, muscle=0.94,
        jaw_w=0.91, chin_len=-0.02, nose_w=1.06, nose_h=-0.01, cheek=0.08, brow=-0.02, lips=1.14,
        eye_rgb=(0.06, 0.03, 0.012), hair_style="mel_puffs", accessory="hairties", number=7,
    ),
    dict(
        id=7, name="Nico", female=False, height=1.00, shoulder=1.04, waist=0.98, hip=0.99, muscle=1.05,
        jaw_w=1.06, chin_len=0.07, nose_w=0.98, nose_h=0.07, cheek=0.02, brow=0.06, lips=0.98,
        eye_rgb=(0.06, 0.16, 0.05), hair_style="nico_bun", accessory="beard", number=8,
    ),
    dict(
        id=8, name="Lia", female=True, height=0.97, shoulder=0.90, waist=0.86, hip=1.05, muscle=0.93,
        jaw_w=0.90, chin_len=-0.03, nose_w=1.04, nose_h=0.02, cheek=0.06, brow=-0.03, lips=1.10,
        eye_rgb=(0.11, 0.065, 0.018), hair_style="lia_locs", accessory="headband_locs", number=9,
    ),
    dict(
        id=9, name="Caio", female=False, height=0.99, shoulder=1.02, waist=0.97, hip=0.98, muscle=1.01,
        jaw_w=1.00, chin_len=0.03, nose_w=1.00, nose_h=0.04, cheek=0.04, brow=0.02, lips=1.00,
        eye_rgb=(0.07, 0.14, 0.06), hair_style="caio_beanie", accessory="beanie", number=10,
    ),
    dict(
        id=10, name="Sol", female=True, height=0.96, shoulder=0.89, waist=0.86, hip=1.03, muscle=0.91,
        jaw_w=0.88, chin_len=-0.04, nose_w=0.91, nose_h=0.04, cheek=0.07, brow=-0.03, lips=1.02,
        eye_rgb=(0.05, 0.20, 0.12), hair_style="sol_braids", accessory="braid_ties", number=11,
    ),
    dict(
        id=11, name="Ivo", female=False, height=1.03, shoulder=1.05, waist=0.96, hip=0.98, muscle=1.06,
        jaw_w=1.07, chin_len=0.09, nose_w=0.96, nose_h=0.06, cheek=0.01, brow=0.06, lips=0.96,
        eye_rgb=(0.08, 0.18, 0.34), hair_style="ivo_spiky", accessory=None, number=12,
    ),
]

CUSTOM_SPEC = dict(
    id=-1, name="Custom", female=False, height=1.00, shoulder=1.01, waist=0.95, hip=0.98, muscle=1.02,
    jaw_w=1.00, chin_len=0.03, nose_w=0.98, nose_h=0.04, cheek=0.03, brow=0.03, lips=1.02,
    eye_rgb=(0.06, 0.03, 0.012), hair_style="none", accessory=None, number=10,
)

ROSTER_COLORS = [
    ("b56b49", "281e2d", "ffdb45"),
    ("ffbd83", "803e23", "78e5ee"),
    ("df9161", "432035", "fa699f"),
    ("884a36", "ffda78", "4ef2bf"),
    ("ffd1a1", "24203d", "ff7293"),
    ("be7040", "171a2e", "8aff4f"),
    ("804633", "341e2b", "ffb22b"),
    ("f3ad78", "b93c26", "fae557"),
    ("a45e42", "492859", "51ecdc"),
    ("eb9f6c", "25324d", "ff8042"),
    ("ffc493", "f69a33", "842df1"),
    ("92563e", "dce5ff", "f95371"),
]

MATERIAL_SLOTS = ["Skin", "Eye", "Mouth", "Hair", "KitJersey", "KitShorts", "KitSocks", "Boots", "Accessory"]


def hex_to_linear(hex_str: str):
    c = [int(hex_str[i:i + 2], 16) / 255.0 for i in (0, 2, 4)]
    return tuple((x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4) for x in c)


def smoothstep(edge0, edge1, x):
    t = max(0.0, min(1.0, (x - edge0) / max(1e-6, edge1 - edge0)))
    return t * t * (3.0 - 2.0 * t)


def load_makehuman_base():
    verts, uvs, faces, groups = [], [], [], {}
    active_g = "none"
    with (ROOT / "base.obj").open("r", encoding="utf-8") as f:
        for line in f:
            a = line.split()
            if not a:
                continue
            if a[0] == "v":
                verts.append(Vector((float(a[1]), float(a[2]), float(a[3]))))
            elif a[0] == "vt":
                uvs.append((float(a[1]), float(a[2])))
            elif a[0] == "g":
                active_g = a[1]
                groups.setdefault(active_g, set())
            elif a[0] == "f":
                pts = []
                for tok in a[1:]:
                    p = tok.split("/")
                    vi = int(p[0]) - 1
                    ti = int(p[1]) - 1 if len(p) > 1 and p[1] else 0
                    pts.append((vi, ti))
                    groups[active_g].add(vi)
                faces.append((active_g, pts))
    with (ROOT / "weights.json").open("r", encoding="utf-8") as f:
        weights = json.load(f)["weights"]
    return verts, uvs, faces, groups, weights


def map_mh_bone_to_ue(mh_name: str) -> str:
    if mh_name in ("root", "pelvis.L", "pelvis.R"):
        return "pelvis"
    if mh_name == "spine05":
        return "spine_01"
    if mh_name == "spine04":
        return "spine_02"
    if mh_name == "spine03":
        return "spine_03"
    if mh_name == "spine02":
        return "spine_04"
    if mh_name in ("spine01", "breast.L", "breast.R"):
        return "spine_05"
    if mh_name in ("neck01", "neck02"):
        return "neck_01"
    if mh_name == "neck03":
        return "neck_02"
    if mh_name in ("head", "jaw", "eye.L", "eye.R", "special04", "special05.L", "special05.R"):
        return "head"
    if any(mh_name.startswith(p) for p in ("oris", "oculi", "orbicularis", "levator", "risorius", "tongue")):
        return "head"

    side = "_l" if mh_name.endswith(".L") else "_r" if mh_name.endswith(".R") else ""
    base = mh_name[:-2] if side else mh_name
    if base in ("clavicle", "shoulder01"):
        return "clavicle" + side
    if base in ("upperarm01", "upperarm02"):
        return "upperarm" + side
    if base in ("lowerarm01", "lowerarm02"):
        return "lowerarm" + side
    if base == "wrist" or base.startswith("metacarpal"):
        return "hand" + side
    if base.startswith("finger"):
        f_idx, seg = base[6:].split("-")
        fname = {"1": "thumb", "2": "index", "3": "middle", "4": "ring", "5": "pinky"}[f_idx]
        s_idx = min(int(seg), 3)
        return f"{fname}_0{s_idx}{side}"
    if base in ("upperleg01", "upperleg02"):
        return "thigh" + side
    if base in ("lowerleg01", "lowerleg02"):
        return "calf" + side
    if base == "foot":
        return "foot" + side
    if base.startswith("toe"):
        return "ball" + side
    return "pelvis"


def build_ue_vertex_weights(mh_weights: dict, num_verts: int) -> list:
    per_vert = [{} for _ in range(num_verts)]
    for mh_bone, entries in mh_weights.items():
        ue_bone = map_mh_bone_to_ue(mh_bone)
        for vi, w in entries:
            if w > 1e-5 and vi < num_verts:
                per_vert[vi][ue_bone] = per_vert[vi].get(ue_bone, 0.0) + float(w)
    for d in per_vert:
        tot = sum(d.values())
        if tot > 1e-6:
            items = sorted(d.items(), key=lambda kv: -kv[1])[:4]
            s = sum(v for _, v in items)
            d.clear()
            for k, v in items:
                d[k] = v / s
    return per_vert


# ---------------------------------------------------------------------------
# Texture Generation
# ---------------------------------------------------------------------------
def save_rgba_image(name: str, buf: np.ndarray, path: Path):
    h, w, _ = buf.shape
    img = bpy.data.images.new(name, w, h, alpha=True, float_buffer=False)
    img.pixels.foreach_set(np.clip(buf, 0.0, 1.0).astype(np.float32).ravel())
    img.filepath_raw = str(path)
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def dilate_uv_mask(img: np.ndarray, valid: np.ndarray, radius: int = 14) -> np.ndarray:
    out = img.copy()
    mask = valid.copy()
    for _ in range(radius):
        if mask.all():
            break
        acc = np.zeros_like(out)
        cnt = np.zeros(mask.shape, dtype=np.float32)
        for dy, dx in ((-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (-1, 1), (1, -1), (1, 1)):
            sm = np.roll(np.roll(mask, dy, axis=0), dx, axis=1)
            si = np.roll(np.roll(out, dy, axis=0), dx, axis=1)
            if dy > 0:
                sm[:dy, :] = False
            elif dy < 0:
                sm[dy:, :] = False
            if dx > 0:
                sm[:, :dx] = False
            elif dx < 0:
                sm[:, dx:] = False
            w = 1.0 if (dy == 0 or dx == 0) else 0.707
            acc[sm] += si[sm] * w
            cnt[sm] += w
        fill = (~mask) & (cnt > 0)
        if not fill.any():
            break
        out[fill] = acc[fill] / cnt[fill, None]
        mask[fill] = True
    return out


def value_noise_2d(h: int, w: int, grid: int, seed: int) -> np.ndarray:
    rng = np.random.default_rng(seed)
    coarse = rng.random((grid, grid), dtype=np.float32)
    y = np.linspace(0, grid, h, endpoint=False)
    x = np.linspace(0, grid, w, endpoint=False)
    yi = np.floor(y).astype(int) % grid
    xi = np.floor(x).astype(int) % grid
    yf = (y - np.floor(y))[:, None]
    xf = (x - np.floor(x))[None, :]
    yf = yf * yf * (3 - 2 * yf)
    xf = xf * xf * (3 - 2 * xf)
    yi1 = (yi + 1) % grid
    xi1 = (xi + 1) % grid
    return (
        (coarse[yi[:, None], xi[None, :]] * (1 - xf) + coarse[yi[:, None], xi1[None, :]] * xf) * (1 - yf)
        + (coarse[yi1[:, None], xi[None, :]] * (1 - xf) + coarse[yi1[:, None], xi1[None, :]] * xf) * yf
    )


def generate_skin_textures(verts, uvs, faces, groups):
    size = 1024
    print("Generating skin textures (1024x1024 + Cycles AO)...")

    bpy.ops.wm.read_factory_settings(use_empty=True)
    bm = bmesh.new()
    body_v_map = {vi: bm.verts.new(mh_to_bl(verts[vi])) for vi in sorted(groups["body"])}
    bm.verts.ensure_lookup_table()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    for grp, pts in faces:
        if grp != "body":
            continue
        f_verts = [body_v_map[vi] for vi, _ in pts]
        if len(set(f_verts)) < 3:
            continue
        try:
            f = bm.faces.new(f_verts)
            for loop, (_, ti) in zip(f.loops, pts):
                loop[uv_layer].uv = uvs[ti]
        except ValueError:
            pass
    bm.normal_update()
    mesh_data = bpy.data.meshes.new("BakeBody")
    bm.to_mesh(mesh_data)
    bm.free()
    for p in mesh_data.polygons:
        p.use_smooth = True
    obj = bpy.data.objects.new("BakeBody", mesh_data)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)

    ao_img = bpy.data.images.new("AO_Bake", size, size, alpha=False, float_buffer=True)
    mat = bpy.data.materials.new("BakeMat")
    mat.use_nodes = True
    tex_node = mat.node_tree.nodes.new("ShaderNodeTexImage")
    tex_node.image = ao_img
    mat.node_tree.nodes.active = tex_node
    obj.data.materials.append(mat)

    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 16
    scene.cycles.use_adaptive_sampling = True
    scene.render.bake.margin = 12
    bpy.ops.object.bake(type="AO")
    ao_flat = np.array(ao_img.pixels[:], dtype=np.float32).reshape((size, size, 4))[:, :, 0]

    # Rasterize exact 3D MakeHuman coordinates in UV space
    pos_buf = np.zeros((size, size, 3), dtype=np.float32)
    valid = np.zeros((size, size), dtype=bool)
    for grp, pts in faces:
        if grp != "body":
            continue
        tris = [(pts[0], pts[1], pts[2])]
        if len(pts) == 4:
            tris.append((pts[0], pts[2], pts[3]))
        for (vi0, ti0), (vi1, ti1), (vi2, ti2) in tris:
            u0, v0 = uvs[ti0][0] * (size - 1), uvs[ti0][1] * (size - 1)
            u1, v1 = uvs[ti1][0] * (size - 1), uvs[ti1][1] * (size - 1)
            u2, v2 = uvs[ti2][0] * (size - 1), uvs[ti2][1] * (size - 1)
            x0, x1 = max(0, int(math.floor(min(u0, u1, u2)))), min(size - 1, int(math.ceil(max(u0, u1, u2))))
            y0, y1 = max(0, int(math.floor(min(v0, v1, v2)))), min(size - 1, int(math.ceil(max(v0, v1, v2))))
            denom = (v1 - v2) * (u0 - u2) + (u2 - u1) * (v0 - v2)
            if abs(denom) < 1e-8:
                continue
            xs = np.arange(x0, x1 + 1, dtype=np.float32)[None, :]
            ys = np.arange(y0, y1 + 1, dtype=np.float32)[:, None]
            w0 = ((v1 - v2) * (xs - u2) + (u2 - u1) * (ys - v2)) / denom
            w1 = ((v2 - v0) * (xs - u2) + (u0 - u2) * (ys - v2)) / denom
            w2 = 1.0 - w0 - w1
            inside = (w0 >= -1e-3) & (w1 >= -1e-3) & (w2 >= -1e-3)
            if not inside.any():
                continue
            p0 = np.array(verts[vi0][:], dtype=np.float32)
            p1 = np.array(verts[vi1][:], dtype=np.float32)
            p2 = np.array(verts[vi2][:], dtype=np.float32)
            p_interp = w0[..., None] * p0 + w1[..., None] * p1 + w2[..., None] * p2
            pos_buf[y0:y1 + 1, x0:x1 + 1][inside] = p_interp[inside]
            valid[y0:y1 + 1, x0:x1 + 1][inside] = True

    pos_buf = dilate_uv_mask(pos_buf, valid, radius=14)
    X, Y, Z = pos_buf[:, :, 0], pos_buf[:, :, 1], pos_buf[:, :, 2]

    alb = np.ones((size, size, 4), dtype=np.float32)
    alb[:, :, 0] = 0.99
    alb[:, :, 1] = 0.98
    alb[:, :, 2] = 0.97

    n1 = value_noise_2d(size, size, 128, 11)
    n2 = value_noise_2d(size, size, 256, 23)
    n3 = value_noise_2d(size, size, 48, 7)
    pores = (n1 * 0.5 + n2 * 0.5) - 0.5
    melanin = n3 - 0.5
    alb[:, :, 0] += pores * 0.025 + melanin * 0.03
    alb[:, :, 1] += pores * 0.025 + melanin * 0.02
    alb[:, :, 2] += pores * 0.020 + melanin * 0.01

    # Cheek, nose tip, ear warmth
    cheek_d = np.sqrt(((np.abs(X) - 0.42) / 0.24) ** 2 + ((Y - 7.04) / 0.20) ** 2 + ((Z - 1.24) / 0.30) ** 2)
    cheek_m = np.clip(1.0 - cheek_d, 0.0, 1.0) ** 2
    nose_d = np.sqrt((X / 0.14) ** 2 + ((Y - 6.91) / 0.14) ** 2 + ((Z - 1.60) / 0.18) ** 2)
    nose_m = np.clip(1.0 - nose_d, 0.0, 1.0) ** 2
    ear_m = np.clip((np.abs(X) - 0.72) / 0.18, 0.0, 1.0) * np.clip(1.0 - np.abs(Y - 7.16) / 0.35, 0.0, 1.0)
    warm = np.clip(cheek_m * 0.45 + nose_m * 0.35 + ear_m * 0.40, 0.0, 1.0)
    alb[:, :, 1] *= (1.0 - 0.15 * warm)
    alb[:, :, 2] *= (1.0 - 0.19 * warm)

    # Pixel-accurate balanced lips centered on exact seam Y = 6.675, Z > 1.48!
    lip_seam_y = 6.676 - 0.016 * (X / 0.22) ** 2
    upper_lip = np.exp(-((Y - (lip_seam_y + 0.022 + 0.005 * np.cos(np.clip(X / 0.08, -1, 1) * math.pi))) / 0.021) ** 2)
    lower_lip = np.exp(-((Y - (lip_seam_y - 0.028)) / 0.026) ** 2)
    lip_x = np.clip(1.0 - (X / 0.21) ** 2, 0.0, 1.0)
    lip_z = np.clip((Z - 1.47) / 0.09, 0.0, 1.0)
    lip_m = np.clip(upper_lip * 0.85 + lower_lip * 0.95, 0.0, 1.0) * lip_x * lip_z
    seam_m = np.exp(-((Y - lip_seam_y) / 0.008) ** 2) * np.clip(1.0 - (X / 0.20) ** 2, 0.0, 1.0) * lip_z
    alb[:, :, 0] *= (1.0 - 0.12 * lip_m)
    alb[:, :, 1] *= (1.0 - 0.30 * lip_m)
    alb[:, :, 2] *= (1.0 - 0.28 * lip_m)
    alb[:, :, :3] *= (1.0 - 0.48 * seam_m[:, :, None])

    # Fuller natural eyebrows on exact brow bone Y = 7.42 + arch, Z > 1.25
    ax = np.abs(X)
    brow_y = 7.415 + 0.036 * np.sin(np.clip((ax - 0.11) / 0.38, 0.0, 1.0) * math.pi)
    brow_h = 0.030 * (1.0 - 0.35 * np.clip((ax - 0.28) / 0.24, 0.0, 1.0))
    brow_d = np.sqrt(((ax - 0.295) / 0.20) ** 2 + ((Y - brow_y) / brow_h) ** 2)
    brow_fine = 0.86 + 0.14 * np.sin(ax * 560.0 + Y * 110.0 + n1 * 3.0)
    brow_m = np.clip((1.0 - brow_d) * 1.45, 0.0, 1.0) ** 1.15 * np.clip((Z - 1.24) / 0.12, 0.0, 1.0) * brow_fine
    alb[:, :, :3] *= (1.0 - 0.72 * brow_m[:, :, None])

    # Eyelid socket AO & upper/lower lashline
    eye_d = np.sqrt(((ax - 0.308) / 0.155) ** 2 + ((Y - 7.284) / 0.075) ** 2)
    lash_ring = np.exp(-((eye_d - 0.74) / 0.14) ** 2) * np.clip((Z - 1.28) / 0.08, 0.0, 1.0)
    socket_ao = np.clip(1.0 - eye_d / 1.45, 0.0, 1.0) * np.clip((Z - 1.20) / 0.16, 0.0, 1.0)
    alb[:, :, :3] *= (1.0 - 0.45 * lash_ring[:, :, None] - 0.08 * socket_ao[:, :, None])

    # Nostrils
    nostril_d = np.sqrt(((ax - 0.095) / 0.05) ** 2 + ((Y - 6.86) / 0.04) ** 2 + ((Z - 1.54) / 0.07) ** 2)
    nostril_m = np.clip(1.0 - nostril_d, 0.0, 1.0) ** 1.5
    alb[:, :, :3] *= (1.0 - 0.55 * nostril_m[:, :, None])

    ao_clean = np.clip(ao_flat, 0.25, 1.0)
    alb[:, :, :3] *= (0.85 + 0.15 * ao_clean[:, :, None])
    save_rgba_image("SkinAlbedo", alb, TEX_DIR / "T_Fut_Skin_Albedo.png")

    orm = np.zeros((size, size, 4), dtype=np.float32)
    orm[:, :, 0] = ao_clean
    tzone = np.clip(1.0 - np.sqrt((X / 0.30) ** 2 + ((Y - 7.38) / 0.36) ** 2), 0.0, 1.0) * np.clip((Z - 1.15) / 0.25, 0.0, 1.0)
    orm[:, :, 1] = np.clip(1.0 - 0.30 * lip_m - 0.14 * tzone - 0.14 * nose_m + 0.06 * pores, 0.55, 1.10)
    orm[:, :, 3] = 1.0
    save_rgba_image("SkinORM", orm, TEX_DIR / "T_Fut_Skin_ORM.png")

    height_field = pores * 0.35 + brow_m * 0.40 - lip_m * 0.12
    gy, gx = np.gradient(height_field)
    nx, ny, nz = -gx * 2.0, gy * 2.0, np.ones_like(gx)
    nlen = np.sqrt(nx * nx + ny * ny + nz * nz)
    nrm = np.zeros((size, size, 4), dtype=np.float32)
    nrm[:, :, 0] = 0.5 + 0.5 * (nx / nlen)
    nrm[:, :, 1] = 0.5 + 0.5 * (ny / nlen)
    nrm[:, :, 2] = 0.5 + 0.5 * (nz / nlen)
    nrm[:, :, 3] = 1.0
    save_rgba_image("SkinN", nrm, TEX_DIR / "T_Fut_Skin_N.png")


def generate_eye_textures():
    size = 512
    print("Generating eye textures (512x512)...")
    yy, xx = np.mgrid[0:size, 0:size].astype(np.float32)
    dx = (xx - size * 0.5) / (size * 0.5)
    dy = (yy - size * 0.5) / (size * 0.5)
    r = np.sqrt(dx * dx + dy * dy)
    ang = np.arctan2(dy, dx)

    fibers = 0.68 + 0.32 * np.sin(ang * 48.0 + np.sin(ang * 13.0) * 1.3) * (0.65 + 0.35 * np.cos(r * 30.0))
    collarette = np.exp(-((r - 0.25) / 0.035) ** 2) * 0.24
    iris_val = np.clip(fibers + collarette, 0.32, 1.0) * (1.0 - 0.68 * np.exp(-((r - 0.42) / 0.032) ** 2))

    pupil_m = np.clip((0.185 - r) / 0.022, 0.0, 1.0)
    iris_m = np.clip((r - 0.17) / 0.022, 0.0, 1.0) * np.clip((0.44 - r) / 0.028, 0.0, 1.0)

    alb = np.ones((size, size, 4), dtype=np.float32)
    # Soft upper-eyelid ambient shadow and natural warm sclera
    lid_shadow = 1.0 - 0.28 * np.clip((dy - 0.02) / 0.58, 0.0, 1.0)
    corner_ao = 1.0 - 0.25 * np.clip((r - 0.42) / 0.58, 0.0, 1.0) ** 1.2
    sclera_shade = 0.88 * lid_shadow * corner_ao
    alb[:, :, 0] = sclera_shade * 0.98
    alb[:, :, 1] = sclera_shade * 0.94
    alb[:, :, 2] = sclera_shade * 0.91
    alb[:, :, :3] = alb[:, :, :3] * (1.0 - iris_m[:, :, None]) + (iris_val * lid_shadow)[:, :, None] * iris_m[:, :, None]
    alb[:, :, :3] *= (1.0 - pupil_m[:, :, None])
    alb[:, :, 3] = iris_m
    save_rgba_image("EyeAlbedo", alb, TEX_DIR / "T_Fut_Eye_Albedo.png")

    nrm = np.zeros((size, size, 4), dtype=np.float32)
    nrm[:, :, 0] = 0.5 + 0.15 * iris_m * np.cos(ang) * np.sin(r * 25.0)
    nrm[:, :, 1] = 0.5 + 0.15 * iris_m * np.sin(ang) * np.sin(r * 25.0)
    nrm[:, :, 2] = 0.98
    nrm[:, :, 3] = 1.0
    save_rgba_image("EyeN", nrm, TEX_DIR / "T_Fut_Eye_N.png")

    orm = np.zeros((size, size, 4), dtype=np.float32)
    orm[:, :, 0] = 0.85 + 0.15 * np.clip(1.0 - r * 0.8, 0.0, 1.0)
    orm[:, :, 1] = 0.35
    orm[:, :, 3] = 1.0
    save_rgba_image("EyeORM", orm, TEX_DIR / "T_Fut_Eye_ORM.png")


def generate_hair_and_fabric_textures():
    size = 512
    print("Generating hair, fabric, boots, and digit atlas textures...")
    u = np.linspace(0, 1, size, dtype=np.float32)[None, :]
    v = np.linspace(0, 1, size, dtype=np.float32)[:, None]
    rng = np.random.default_rng(101)
    strand_fine = np.repeat(rng.uniform(0.68, 1.0, (1, size)).astype(np.float32), size, axis=0)
    wave = 0.88 + 0.12 * np.sin(u * 190.0 + np.sin(v * 12.0) * 1.6)
    root_ao = 0.72 + 0.28 * np.clip(v * 2.2, 0.0, 1.0)

    hair_alb = np.ones((size, size, 4), dtype=np.float32)
    hair_alb[:, :, :3] = (strand_fine * wave * root_ao)[:, :, None]
    save_rgba_image("HairAlbedo", hair_alb, TEX_DIR / "T_Fut_Hair_Albedo.png")

    gx = np.gradient(strand_fine * wave, axis=1) * 3.5
    hair_n = np.zeros((size, size, 4), dtype=np.float32)
    hair_n[:, :, 0] = 0.5 + np.clip(-gx, -0.45, 0.45)
    hair_n[:, :, 1] = 0.5
    hair_n[:, :, 2] = 0.92
    hair_n[:, :, 3] = 1.0
    save_rgba_image("HairN", hair_n, TEX_DIR / "T_Fut_Hair_N.png")

    hair_orm = np.zeros((size, size, 4), dtype=np.float32)
    hair_orm[:, :, 0] = root_ao
    hair_orm[:, :, 1] = 0.85 + 0.15 * strand_fine
    hair_orm[:, :, 3] = 1.0
    save_rgba_image("HairORM", hair_orm, TEX_DIR / "T_Fut_Hair_ORM.png")

    rep = 48.0
    weave = np.sin(u * rep * 2 * math.pi) * np.cos(v * rep * 2 * math.pi) + 0.4 * np.sin(v * rep * 4 * math.pi)
    gy, gx = np.gradient(weave)
    fab_n = np.zeros((size, size, 4), dtype=np.float32)
    fab_n[:, :, 0] = np.clip(0.5 - gx * 0.85, 0.05, 0.95)
    fab_n[:, :, 1] = np.clip(0.5 + gy * 0.85, 0.05, 0.95)
    fab_n[:, :, 2] = 0.92
    fab_n[:, :, 3] = 1.0
    save_rgba_image("FabricN", fab_n, TEX_DIR / "T_Fut_Fabric_N.png")

    fab_orm = np.zeros((size, size, 4), dtype=np.float32)
    fab_orm[:, :, 0] = 0.90 + 0.10 * weave
    fab_orm[:, :, 1] = 0.94 + 0.06 * weave
    fab_orm[:, :, 3] = 1.0
    save_rgba_image("FabricORM", fab_orm, TEX_DIR / "T_Fut_Fabric_ORM.png")

    grain = value_noise_2d(size, size, 128, 77)
    gy, gx = np.gradient(grain)
    boot_n = np.zeros((size, size, 4), dtype=np.float32)
    boot_n[:, :, 0] = np.clip(0.5 - gx * 1.4, 0.05, 0.95)
    boot_n[:, :, 1] = np.clip(0.5 + gy * 1.4, 0.05, 0.95)
    boot_n[:, :, 2] = 0.94
    boot_n[:, :, 3] = 1.0
    save_rgba_image("BootsN", boot_n, TEX_DIR / "T_Fut_Boots_N.png")

    boot_orm = np.zeros((size, size, 4), dtype=np.float32)
    boot_orm[:, :, 0] = 0.86 + 0.14 * grain
    boot_orm[:, :, 1] = 0.72 + 0.16 * grain
    boot_orm[:, :, 2] = 0.15
    boot_orm[:, :, 3] = 1.0
    save_rgba_image("BootsORM", boot_orm, TEX_DIR / "T_Fut_Boots_ORM.png")

    W, H, cw = 2048, 256, 128
    digits = np.zeros((H, W, 4), dtype=np.float32)
    segs = {
        "0": [1, 1, 1, 1, 1, 1, 0], "1": [0, 1, 1, 0, 0, 0, 0], "2": [1, 1, 0, 1, 1, 0, 1],
        "3": [1, 1, 1, 1, 0, 0, 1], "4": [0, 1, 1, 0, 0, 1, 1], "5": [1, 0, 1, 1, 0, 1, 1],
        "6": [1, 0, 1, 1, 1, 1, 1], "7": [1, 1, 1, 0, 0, 0, 0], "8": [1, 1, 1, 1, 1, 1, 1],
        "9": [1, 1, 1, 1, 0, 1, 1],
    }

    def capsule_sdf(px, py, ax, ay, bx, by, r):
        pax, pay = px - ax, py - ay
        bax, bay = bx - ax, by - ay
        t = np.clip((pax * bax + pay * bay) / max(1e-6, bax * bax + bay * bay), 0.0, 1.0)
        return np.sqrt((pax - bax * t) ** 2 + (pay - bay * t) ** 2) - r

    yy, xx = np.mgrid[0:H, 0:cw].astype(np.float32)
    nx, ny = (xx + 0.5) / cw, (yy + 0.5) / H
    L, R, B, M, T, rad = 0.24, 0.76, 0.16, 0.50, 0.84, 0.078
    bars = [(L, T, R, T), (R, T, R, M), (R, M, R, B), (L, B, R, B), (L, M, L, B), (L, T, L, M), (L, M, R, M)]
    for d_idx in range(10):
        sdf = np.full((H, cw), 10.0, dtype=np.float32)
        for s_i, on in enumerate(segs[str(d_idx)]):
            if on:
                sdf = np.minimum(sdf, capsule_sdf(nx, ny, *bars[s_i], rad))
        mask = np.clip(0.5 - sdf * 48.0, 0.0, 1.0)
        x0 = d_idx * cw
        digits[:, x0:x0 + cw, :3] = mask[:, :, None]
        digits[:, x0:x0 + cw, 3] = mask
    save_rgba_image("DigitsAtlas", digits, TEX_DIR / "T_Fut_Digits.png")


# ---------------------------------------------------------------------------
# Morphing & Pose Alignment
# ---------------------------------------------------------------------------
def morph_vertex_mh(v: Vector, spec: dict) -> Vector:
    p = v.copy()
    x, y, z = p.x, p.y, p.z
    shoulder_w = smoothstep(3.2, 5.4, y) * (1.0 - smoothstep(5.5, 6.2, y))
    waist_w = math.exp(-((y - 2.2) / 1.15) ** 2)
    hip_w = math.exp(-((y - 0.15) / 1.1) ** 2)
    p.x *= 1.0 + (spec["shoulder"] - 1.0) * shoulder_w * 0.75 + (spec["waist"] - 1.0) * waist_w * 0.8 + (spec["hip"] - 1.0) * hip_w * 0.7
    if spec["female"] and z > 0.25 and 3.4 < y < 5.0 and abs(x) < 1.8:
        chest = math.exp(-((y - 4.18) / 0.58) ** 2) * math.exp(-((abs(x) - 0.75) / 0.52) ** 2)
        p.z += 0.20 * chest
    elif not spec["female"] and z > 0.2 and 3.6 < y < 5.2 and abs(x) < 1.8:
        pec = math.exp(-((y - 4.35) / 0.55) ** 2) * (1.0 - smoothstep(0.9, 1.8, abs(x)))
        p.z += 0.08 * (spec["muscle"] - 0.95) * pec

    if y > 5.95 and z > 0.2:
        jaw_w = math.exp(-((y - 6.38) / 0.38) ** 2) * smoothstep(0.15, 0.65, abs(x)) * smoothstep(0.35, 1.0, z)
        p.x *= 1.0 + (spec["jaw_w"] - 1.0) * jaw_w * 0.65
        chin_w = math.exp(-(x / 0.35) ** 2) * math.exp(-((y - 6.22) / 0.24) ** 2) * smoothstep(0.7, 1.35, z)
        p.y -= spec["chin_len"] * chin_w
        p.z += spec["chin_len"] * 0.6 * chin_w
        nose_w = math.exp(-(x / 0.22) ** 2) * math.exp(-((y - 6.95) / 0.22) ** 2) * smoothstep(1.2, 1.65, z)
        p.x *= 1.0 + (spec["nose_w"] - 1.0) * nose_w * 0.75
        p.z += spec["nose_h"] * nose_w
        cheek_w = math.exp(-((abs(x) - 0.45) / 0.22) ** 2) * math.exp(-((y - 7.05) / 0.20) ** 2) * smoothstep(0.85, 1.35, z)
        p.z += spec["cheek"] * cheek_w
        p.x += math.copysign(spec["cheek"] * 0.5 * cheek_w, x) if abs(x) > 0.01 else 0.0
        brow_w = (1.0 - smoothstep(0.3, 0.6, abs(x))) * math.exp(-((y - 7.46) / 0.16) ** 2) * smoothstep(1.1, 1.5, z)
        p.z += spec["brow"] * brow_w
        lip_w = math.exp(-(x / 0.24) ** 2) * math.exp(-((y - 6.69) / 0.09) ** 2) * smoothstep(1.2, 1.48, z)
        p.z += (spec["lips"] - 1.0) * 0.16 * lip_w

    # Keep mesh height=1.0 in FBX so every limb aligns 1:1 with SK_Mannequin joints;
    # per-athlete height variation (0.95..1.03) is applied cleanly in Unreal via MeshComp scale!
    return p


def load_manny_template():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(ROOT / "Manny.fbx"), use_anim=False)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    manny_mesh = next(o for o in bpy.data.objects if o.type == "MESH")
    empty = arm.parent
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    manny_mesh.select_set(True)
    bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
    bpy.data.objects.remove(manny_mesh, do_unlink=True)
    if empty:
        bpy.data.objects.remove(empty, do_unlink=True)
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    return arm


def align_mh_mesh_to_manny_pose(mh_verts, mh_weights_ue, groups, manny_arm):
    def jcenter(name):
        pts = [mh_to_bl(mh_verts[i]) for i in groups[name]]
        return sum(pts, Vector()) / len(pts)

    mh_sh_l, mh_el_l, mh_ha_l = jcenter("joint-l-shoulder"), jcenter("joint-l-elbow"), jcenter("joint-l-hand")
    mh_sh_r = Vector((-mh_sh_l.x, mh_sh_l.y, mh_sh_l.z))
    mh_el_r = Vector((-mh_el_l.x, mh_el_l.y, mh_el_l.z))
    mh_ha_r = Vector((-mh_ha_l.x, mh_ha_l.y, mh_ha_l.z))
    mh_th_l, mh_kn_l, mh_an_l = jcenter("joint-l-upper-leg"), jcenter("joint-l-knee"), jcenter("joint-l-ankle")
    mh_th_r = Vector((-mh_th_l.x, mh_th_l.y, mh_th_l.z))
    mh_kn_r = Vector((-mh_kn_l.x, mh_kn_l.y, mh_kn_l.z))
    mh_an_r = Vector((-mh_an_l.x, mh_an_l.y, mh_an_l.z))

    def bone_h(name):
        return manny_arm.matrix_world @ manny_arm.data.bones[name].head_local

    q_up_l = (mh_el_l - mh_sh_l).normalized().rotation_difference((bone_h("lowerarm_l") - bone_h("upperarm_l")).normalized())
    q_lo_l = (mh_ha_l - mh_el_l).normalized().rotation_difference((bone_h("hand_l") - bone_h("lowerarm_l")).normalized())
    q_up_r = (mh_el_r - mh_sh_r).normalized().rotation_difference((bone_h("lowerarm_r") - bone_h("upperarm_r")).normalized())
    q_lo_r = (mh_ha_r - mh_el_r).normalized().rotation_difference((bone_h("hand_r") - bone_h("lowerarm_r")).normalized())
    q_th_l = (mh_kn_l - mh_th_l).normalized().rotation_difference((bone_h("calf_l") - bone_h("thigh_l")).normalized())
    q_ca_l = (mh_an_l - mh_kn_l).normalized().rotation_difference((bone_h("foot_l") - bone_h("calf_l")).normalized())
    q_th_r = (mh_kn_r - mh_th_r).normalized().rotation_difference((bone_h("calf_r") - bone_h("thigh_r")).normalized())
    q_ca_r = (mh_an_r - mh_kn_r).normalized().rotation_difference((bone_h("foot_r") - bone_h("calf_r")).normalized())

    hand_l_bones = {"hand_l"} | {f"{f}_0{i}_l" for f in ("thumb", "index", "middle", "ring", "pinky") for i in (1, 2, 3)}
    hand_r_bones = {"hand_r"} | {f"{f}_0{i}_r" for f in ("thumb", "index", "middle", "ring", "pinky") for i in (1, 2, 3)}

    def transform_chain(p, pivot1, q1, pivot2, q2, w1, w2):
        res = p.copy()
        if w1 + w2 > 1e-4:
            res = res.lerp(pivot1 + q1 @ (res - pivot1), min(1.0, w1 + w2))
        if w2 > 1e-4:
            piv2_rot = pivot1 + q1 @ (pivot2 - pivot1)
            q_rel = q2 @ q1.inverted()
            res = res.lerp(piv2_rot + q_rel @ (res - piv2_rot), min(1.0, w2))
        return res

    out_bl = []
    min_z = 999.0
    for i, mh_v in enumerate(mh_verts):
        p = mh_to_bl(mh_v)
        wd = mh_weights_ue[i]
        w_up_l = wd.get("upperarm_l", 0.0)
        w_lo_l = wd.get("lowerarm_l", 0.0) + sum(wd.get(b, 0.0) for b in hand_l_bones)
        w_up_r = wd.get("upperarm_r", 0.0)
        w_lo_r = wd.get("lowerarm_r", 0.0) + sum(wd.get(b, 0.0) for b in hand_r_bones)
        w_th_l = wd.get("thigh_l", 0.0)
        w_ca_l = wd.get("calf_l", 0.0) + wd.get("foot_l", 0.0) + wd.get("ball_l", 0.0)
        w_th_r = wd.get("thigh_r", 0.0)
        w_ca_r = wd.get("calf_r", 0.0) + wd.get("foot_r", 0.0) + wd.get("ball_r", 0.0)

        if w_up_l + w_lo_l > 0.01:
            p = transform_chain(p, mh_sh_l, q_up_l, mh_el_l, q_lo_l, w_up_l, w_lo_l)
        if w_up_r + w_lo_r > 0.01:
            p = transform_chain(p, mh_sh_r, q_up_r, mh_el_r, q_lo_r, w_up_r, w_lo_r)
        if w_th_l + w_ca_l > 0.01:
            p = transform_chain(p, mh_th_l, q_th_l, mh_kn_l, q_ca_l, w_th_l, w_ca_l)
        if w_th_r + w_ca_r > 0.01:
            p = transform_chain(p, mh_th_r, q_th_r, mh_kn_r, q_ca_r, w_th_r, w_ca_r)
        if p.z < min_z:
            min_z = p.z
        out_bl.append(p)

    z_shift = 0.018 - min_z
    for p in out_bl:
        p.z += z_shift
    return out_bl


# ---------------------------------------------------------------------------
# Smooth Parametric Sports Uniforms (Zero jagged polygon edges!)
# ---------------------------------------------------------------------------
def shrinkwrap_point(bvh: BVHTree, target_pt: Vector, axis_center: Vector, offset: float, min_r: float = 0.0) -> Vector:
    """Snap point radially onto body BVH + offset outward, respecting min_r to bridge chest/waist hollows."""
    hit, nrm, _, dist = bvh.find_nearest(target_pt)
    if hit is None:
        return target_pt
    radial = hit - axis_center
    radial_len = radial.length
    if radial_len < min_r and radial_len > 1e-4:
        hit = axis_center + radial * (min_r / radial_len)
    out = hit + nrm * offset
    return out


def sample_radial_shell(bvh: BVHTree, center: Vector, axis_u: Vector, axis_v: Vector, angles: list, max_r: float, offset: float, smooth_bridge: float = 0.0):
    """Raycast/sample clean circular contour around an anatomical cross-section so garment edges are 100% smooth."""
    pts = []
    for ang in angles:
        dir_v = (axis_u * math.cos(ang) + axis_v * math.sin(ang)).normalized()
        # Cast ray inward from outside shell toward center
        origin = center + dir_v * max_r
        hit, nrm, _, _ = bvh.ray_cast(origin, -dir_v, max_r * 1.15)
        if hit is None:
            hit, nrm, _, _ = bvh.find_nearest(center + dir_v * (max_r * 0.45))
            if hit is None:
                hit = center + dir_v * (max_r * 0.4)
        r_hit = max(0.01, (hit - center).dot(dir_v))
        pts.append((hit, dir_v, r_hit))

    # Smooth radial distances (bridges sternum/cleavage/glute hollows so clothes drape like cloth!)
    rs = [p[2] for p in pts]
    if smooth_bridge > 0.0:
        n = len(rs)
        mean_r = sum(rs) / n
        for _ in range(3):
            rs_new = []
            for i in range(n):
                nbr = 0.25 * rs[(i - 1) % n] + 0.50 * rs[i] + 0.25 * rs[(i + 1) % n]
                # Never shrink inward below raw body; only fill hollows outward!
                rs_new.append(max(rs[i], nbr * (1.0 - smooth_bridge) + max(nbr, rs[i]) * smooth_bridge))
            rs = rs_new
        # Guarantee smooth convex-ish cloth drape across front chest & waist
        for i in range(n):
            rs[i] = max(rs[i], 0.25 * rs[(i - 1) % n] + 0.50 * rs[i] + 0.25 * rs[(i + 1) % n] - 0.002)

    return [center + pts[i][1] * (rs[i] + offset) for i in range(len(pts))]


def make_smooth_jersey(bm_body: bmesh.types.BMesh, arm, pelvis_z: float, neck_z: float, mat_jersey: int, mat_acc: int) -> bmesh.types.BMesh:
    """Construct a full-shoulder tailored athletic football jersey via clean plane cuts & smooth cloth drape."""
    bm = bm_body.copy()
    uv0 = None
    uv1 = None
    for l in bm.loops.layers.uv:
        if l.name == "UVMap":
            uv0 = l
        elif l.name == "UVMap_Number":
            uv1 = l
    if uv0 is None:
        uv0 = bm.loops.layers.uv.new("UVMap")
    if uv1 is None:
        uv1 = bm.loops.layers.uv.new("UVMap_Number")

    non_skin = [f for f in bm.faces if f.material_index != 0]
    if non_skin:
        bmesh.ops.delete(bm, geom=non_skin, context="FACES")

    sh_l = arm.matrix_world @ arm.data.bones["upperarm_l"].head_local
    sh_r = arm.matrix_world @ arm.data.bones["upperarm_r"].head_local
    el_l = arm.matrix_world @ arm.data.bones["lowerarm_l"].head_local
    el_r = arm.matrix_world @ arm.data.bones["lowerarm_r"].head_local

    def bisect_keep(plane_co, plane_no, keep_positive=True):
        geom = list(bm.verts) + list(bm.edges) + list(bm.faces)
        bmesh.ops.bisect_plane(
            bm, geom=geom, dist=1e-5,
            plane_co=plane_co, plane_no=plane_no,
            clear_outer=not keep_positive, clear_inner=keep_positive,
        )

    # 1) Clean bottom hem sitting cleanly over shorts waistband (avoiding thigh-lift poke-through)
    z_hem = pelvis_z + 0.005
    bisect_keep(Vector((0, 0, z_hem)), Vector((0, 0, 1)), keep_positive=True)

    # 2) Delete only the head & upper neck ABOVE a tight circular crew-neck opening around the neck!
    neck_base_z = neck_z - 0.022
    neck_c = Vector((0.0, 0.005, neck_base_z))
    head_del = []
    for f in bm.faces:
        c = f.calc_center_median()
        rad_neck = math.sqrt((c.x / 0.058) ** 2 + ((c.y - neck_c.y) / 0.064) ** 2)
        if c.z > neck_z + 0.015 or (c.z > neck_base_z - 0.016 and rad_neck < 1.0):
            head_del.append(f)
    if head_del:
        bmesh.ops.delete(bm, geom=head_del, context="FACES")

    # 3) Clean razor-straight short sleeve cuffs (ONLY bisect faces on each arm outside the shoulder!)
    for side, sh, el in ((1, sh_l, el_l), (-1, sh_r, el_r)):
        arm_dir = (el - sh).normalized()
        cuff_co = sh + arm_dir * ((el - sh).length * 0.62)
        arm_verts = [v for v in bm.verts if side * v.co.x > abs(sh.x) + 0.015]
        arm_vset = set(arm_verts)
        arm_edges = [e for e in bm.edges if e.verts[0] in arm_vset or e.verts[1] in arm_vset]
        arm_faces = [f for f in bm.faces if any(v in arm_vset for v in f.verts)]
        if arm_faces:
            bmesh.ops.bisect_plane(
                bm, geom=arm_verts + arm_edges + arm_faces, dist=1e-5,
                plane_co=cuff_co, plane_no=-arm_dir,
                clear_outer=False, clear_inner=True,
            )

    # 4) Tailor the jersey silhouette: drape smoothly across chest/pectorals so no chest mounds show!
    bm.normal_update()
    boundary_verts = {v for e in bm.edges if e.is_boundary for v in e.verts}
    torso_interior = [v for v in bm.verts if v not in boundary_verts and abs(v.co.x) < 0.21 and v.co.z < neck_base_z - 0.03]
    for _ in range(14):
        bmesh.ops.smooth_vert(bm, verts=torso_interior, factor=0.80, use_axis_x=True, use_axis_y=True, use_axis_z=False)
    front_chest = [v for v in torso_interior if v.co.y < -0.01 and (pelvis_z + 0.06) < v.co.z < (neck_base_z - 0.03) and abs(v.co.x) < 0.16]
    if front_chest:
        # Compute smooth midline profile per Z band (ignoring dense nipple rings at |x|~0.08..0.11!)
        mid_vs = [v for v in front_chest if abs(v.co.x) < 0.045]
        mid_y_chest = sorted(v.co.y for v in mid_vs)[len(mid_vs) // 3] if mid_vs else -0.13
        for v in front_chest:
            t_up = smoothstep(pelvis_z + 0.05, neck_base_z - 0.14, v.co.z) * (1.0 - 0.55 * smoothstep(neck_base_z - 0.12, neck_base_z - 0.03, v.co.z))
            arch_y = (mid_y_chest - 0.020 * t_up) + 0.062 * (abs(v.co.x) / 0.16) ** 1.7
            # Blend aggressively toward clean tailored cloth cylinder, completely erasing chest anatomy!
            w_tailor = (1.0 - smoothstep(0.11, 0.16, abs(v.co.x))) * smoothstep(pelvis_z + 0.06, pelvis_z + 0.16, v.co.z)
            v.co.y = (1.0 - 0.92 * w_tailor) * v.co.y + (0.92 * w_tailor) * arch_y
    neck_rim = [v for v in boundary_verts if v.co.z > neck_base_z - 0.05 and abs(v.co.x) < 0.09]
    for _ in range(6):
        bmesh.ops.smooth_vert(bm, verts=neck_rim, factor=0.60, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    bm.normal_update()

    for v in bm.verts:
        t_hem = 1.0 - smoothstep(z_hem, z_hem + 0.12, v.co.z)
        t_collar = smoothstep(neck_base_z - 0.04, neck_base_z, v.co.z) * (1.0 - smoothstep(0.07, 0.14, abs(v.co.x)))
        dist = 0.012 - 0.004 * t_hem - 0.004 * t_collar
        # Shallow diagonal folds where the jersey gathers above the waistband.
        h = v.co.z - z_hem
        gather = smoothstep(.025, .075, h) * (1 - smoothstep(.12, .23, h))
        dist += gather * .003 * math.sin(85*h + 8*math.sin(8*v.co.x) + 5*v.co.y)
        v.co += v.normal * dist
        # Tuck the final 4 cm into the shorts, including during hip flexion.
        tuck = 1.0 - smoothstep(z_hem, z_hem + 0.04, v.co.z)
        v.co.x *= 1.0 - 0.10 * tuck
        v.co.y *= 1.0 - 0.14 * tuck

    b_edges = [e for e in bm.edges if e.is_boundary]
    collar = [e for e in b_edges if all(v.co.z > neck_base_z - 0.07 and abs(v.co.x) < 0.12 for v in e.verts)]
    # Build a continuous rolled edge instead of painting individual triangles.
    collar_faces = set()
    if collar:
        b_edges = [e for e in b_edges if e not in collar]
        rim = {v for e in collar for v in e.verts}
        # The neck leans forward on this rig. Drop the front beneath the
        # clavicles and taper the binding toward the back of the neck.
        directions = {}
        center = Vector((0, -.024, neck_z))
        for v in rim:
            d = Vector((v.co.x, v.co.y + .010, 0)).normalized()
            directions[v] = d
            v.co = center + Vector((.094*d.x, .077*d.y, .026 + .006*d.y - .022*d.y*d.y))
        # Relax the old neckline into the new rim, preventing overlapping folds.
        affected = set(rim)
        for _ in range(3):
            affected |= {e.other_vert(v) for v in affected for e in v.link_edges}
        transition = list(affected - rim)
        for _ in range(8):
            bmesh.ops.smooth_vert(bm, verts=transition, factor=.64, use_axis_x=True, use_axis_y=True, use_axis_z=True)
        last = {v: v for v in rim}
        for width, depth, lift in ((.091,.076,.004),(.076,.065,.014),(.070,.061,.015),(.050,.046,.010)):
            ring = {}
            for v in rim:
                d = directions[v]
                ring[v] = bm.verts.new(Vector((width*d.x, center.y+depth*d.y, v.co.z + lift)))
            for edge in collar:
                a, b = edge.verts
                if edge.link_loops[0].vert == a:
                    a, b = b, a
                collar_faces.add(bm.faces.new((last[a], last[b], ring[b], ring[a])))
            last = ring
    if b_edges:
        ret = bmesh.ops.extrude_edge_only(bm, edges=b_edges)
        ex_vs = [g for g in ret["geom"] if isinstance(g, bmesh.types.BMVert)]
        ex_fs = [g for g in ret["geom"] if isinstance(g, bmesh.types.BMFace)]
        bm.normal_update()
        for v in ex_vs:
            v.co -= v.normal * 0.007
        for f in ex_fs:
            f.smooth = True

    sh_cuff_l = sh_l + (el_l - sh_l) * 0.62
    sh_cuff_r = sh_r + (el_r - sh_r) * 0.62
    ax_l = (el_l - sh_l).normalized()
    ax_r = (el_r - sh_r).normalized()
    for f in bm.faces:
        f.smooth = True
        fc = f.calc_center_median()
        is_collar_band = f in collar_faces
        dist_cuff_l = abs((fc - sh_cuff_l).dot(ax_l)) if fc.x > 0.16 else 9.0
        dist_cuff_r = abs((fc - sh_cuff_r).dot(ax_r)) if fc.x < -0.16 else 9.0
        is_trim = is_collar_band or (dist_cuff_l < 0.024) or (dist_cuff_r < 0.024)
        f.material_index = mat_acc if is_trim else mat_jersey
        for loop in f.loops:
            p = loop.vert.co
            # Planar jersey coordinates for woven stripes and piping, front in the first tile.
            u0 = 0.50 if is_trim else (0.5 + p.x + (1.0 if fc.y > 0 else 0.0))
            loop[uv0].uv = (u0, max(0.05, min(0.95, (p.z - z_hem) / max(0.1, neck_z - z_hem))))
            if fc.y > 0.02 and abs(fc.x) < 0.135 and (pelvis_z + 0.16) < fc.z < (neck_z - 0.10) and not is_trim:
                loop[uv1].uv = ((0.135 - p.x) / 0.27, (p.z - (pelvis_z + 0.16)) / max(0.1, (neck_z - 0.10) - (pelvis_z + 0.16)))
            elif fc.y < -0.02 and -0.125 < fc.x < -0.035 and (neck_z - 0.26) < fc.z < (neck_z - 0.16) and not is_trim:
                loop[uv1].uv = ((p.x - (-0.125)) / 0.09, (p.z - (neck_z - 0.26)) / 0.10)
            else:
                loop[uv1].uv = (0.95, 0.95)

    bm.normal_update()
    return bm


def make_smooth_shorts(bvh_body: BVHTree, arm, mat_shorts: int, mat_acc: int) -> bmesh.types.BMesh:
    """Construct tailored athletic football shorts: waistband + pelvis trunk + two loose leg tubes."""
    bm = bmesh.new()
    uv0 = bm.loops.layers.uv.new("UVMap")
    uv1 = bm.loops.layers.uv.new("UVMap_Number")

    pelvis_z = (arm.matrix_world @ arm.data.bones["pelvis"].head_local).z
    thigh_l = arm.matrix_world @ arm.data.bones["thigh_l"].head_local
    thigh_r = arm.matrix_world @ arm.data.bones["thigh_r"].head_local
    calf_l = arm.matrix_world @ arm.data.bones["calf_l"].head_local

    # 1) Upper pelvis / waistband trunk from fork height up to waist (tucked smoothly under jersey!)
    z_waist = pelvis_z + 0.035
    z_fork = thigh_l.z - 0.035
    n_z = 7
    n_ang = 32
    angles = [2.0 * math.pi * k / n_ang for k in range(n_ang)]
    rings = []
    for iz in range(n_z):
        t = iz / (n_z - 1)
        z = z_fork + (z_waist - z_fork) * t
        c = Vector((0.0, -0.025, z))
        pts = sample_radial_shell(bvh_body, c, Vector((1, 0, 0)), Vector((0, 1, 0)), angles, 0.25, 0.019 - 0.004 * t, smooth_bridge=0.92)
        rings.append([bm.verts.new(p) for p in pts])

    for iz in range(n_z - 1):
        r0, r1 = rings[iz], rings[iz + 1]
        for k in range(n_ang):
            kn = (k + 1) % n_ang
            f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
            fc = f.calc_center_median()
            is_stripe = abs(fc.x) > 0.135 and abs(fc.y + 0.025) < 0.022
            f.material_index = mat_acc if is_stripe else mat_shorts
            f.smooth = True
            for l in f.loops:
                l[uv0].uv = (0.50 if is_stripe else 0.16, iz / n_z)
                l[uv1].uv = (0.95, 0.95)

    # 2) Two tailored shorts leg tubes extending down to mid-thigh above knee!
    z_leg_end = 0.5 * (thigh_l.z + calf_l.z) + 0.045
    for side, th in ((1, thigh_l), (-1, thigh_r)):
        n_l = 9
        n_la = 24
        l_ang = [2.0 * math.pi * k / n_la for k in range(n_la)]
        l_rings = []
        for il in range(n_l):
            t = il / (n_l - 1)
            z = (th.z - 0.02) + (z_leg_end - (th.z - 0.02)) * t
            c = Vector((th.x + side * 0.010 * t, th.y, z))
            off = 0.016 + 0.014 * t  # loose athletic shorts leg flare!
            pts = sample_radial_shell(bvh_body, c, Vector((1, 0, 0)), Vector((0, 1, 0)), l_ang, 0.135, off, smooth_bridge=0.50)
            l_rings.append([bm.verts.new(p) for p in pts])
        for il in range(n_l - 1):
            r0, r1 = l_rings[il], l_rings[il + 1]
            for k in range(n_la):
                kn = (k + 1) % n_la
                f = bm.faces.new((r0[k], r1[k], r1[kn], r0[kn]))
                fc = f.calc_center_median()
                is_stripe = (side * fc.x > th.x * side + 0.06) and abs(fc.y - th.y) < 0.022
                f.material_index = mat_acc if is_stripe else mat_shorts
                f.smooth = True
                for l in f.loops:
                    l[uv0].uv = (0.50 if is_stripe else 0.16, il / n_l)
                    l[uv1].uv = (0.95, 0.95)
        # Turned-in leg hem
        hem_in = [bm.verts.new(v.co + (Vector((th.x, th.y, z_leg_end)) - v.co).normalized() * 0.012 + Vector((0, 0, 0.008))) for v in l_rings[-1]]
        for k in range(n_la):
            kn = (k + 1) % n_la
            f = bm.faces.new((l_rings[-1][k], l_rings[-1][kn], hem_in[kn], hem_in[k]))
            f.material_index = mat_shorts
            f.smooth = True
            for l in f.loops:
                l[uv0].uv = (0.16, 0.1)
                l[uv1].uv = (0.95, 0.95)

    bm.normal_update()
    return bm


def make_smooth_socks(bvh_body: BVHTree, arm, mat_socks: int, mat_acc: int) -> bmesh.types.BMesh:
    """Construct smooth knee-high football socks with shin-guard contour and folded top stripes."""
    bm = bmesh.new()
    uv0 = bm.loops.layers.uv.new("UVMap")
    uv1 = bm.loops.layers.uv.new("UVMap_Number")

    for side in ("_l", "_r"):
        calf = arm.matrix_world @ arm.data.bones["calf" + side].head_local
        foot = arm.matrix_world @ arm.data.bones["foot" + side].head_local
        z_top = calf.z - 0.075  # just below knee
        z_bot = foot.z - 0.015  # tucked cleanly inside cleat cuff!
        n_z, n_a = 20, 24
        angs = [2.0 * math.pi * k / n_a for k in range(n_a)]
        rings = []
        for iz in range(n_z):
            t = iz / (n_z - 1)
            z = z_bot + (z_top - z_bot) * t
            cx = foot.x + (calf.x - foot.x) * t
            cy = foot.y + (calf.y - foot.y) * t
            c = Vector((cx, cy, z))
            shin = smoothstep(0.15, 0.35, t) * (1.0 - smoothstep(0.65, 0.85, t))
            cuff = smoothstep(0.82, 1.0, t)
            pts = sample_radial_shell(bvh_body, c, Vector((1, 0, 0)), Vector((0, 1, 0)), angs, 0.11, 0.005 + 0.005 * cuff, smooth_bridge=0.25)
            # Subtle shin guard front pad (-Y)
            for k, p in enumerate(pts):
                if math.sin(angs[k]) < -0.3:
                    p.y -= 0.007 * shin * (-math.sin(angs[k]))
            rings.append([bm.verts.new(p) for p in pts])
        for iz in range(n_z - 1):
            r0, r1 = rings[iz], rings[iz + 1]
            is_stripe = iz in (n_z - 5, n_z - 3, n_z - 2)
            for k in range(n_a):
                kn = (k + 1) % n_a
                f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
                f.material_index = mat_acc if is_stripe else mat_socks
                f.smooth = True
                for l in f.loops:
                    l[uv0].uv = (0.50 if is_stripe else 0.16, iz / n_z)
                    l[uv1].uv = (0.95, 0.95)
        # Folded cuff lip
        cuff_in = [bm.verts.new(v.co + (Vector((calf.x, calf.y, z_top)) - v.co).normalized() * 0.007 - Vector((0, 0, 0.006))) for v in rings[-1]]
        for k in range(n_a):
            kn = (k + 1) % n_a
            f = bm.faces.new((rings[-1][k], rings[-1][kn], cuff_in[kn], cuff_in[k]))
            f.material_index = mat_socks
            f.smooth = True
            for l in f.loops:
                l[uv0].uv = (0.16, 0.9)
                l[uv1].uv = (0.95, 0.95)

    bm.normal_update()
    return bm


def make_football_cleat(side: int, foot_verts_bl: list, mat_boots: int, mat_accent: int) -> bmesh.types.BMesh:
    bm = bmesh.new()
    uv0 = bm.loops.layers.uv.new("UVMap")
    uv1 = bm.loops.layers.uv.new("UVMap_Number")
    xs = [v.x for v in foot_verts_bl]
    ys = [v.y for v in foot_verts_bl]
    cx = 0.5 * (min(xs) + max(xs))
    y_toe, y_heel = min(ys) - 0.015, max(ys) + 0.012
    w_half = 0.5 * (max(xs) - min(xs)) + 0.011
    z_sole = 0.008

    y_steps = [0.0, 0.10, 0.25, 0.42, 0.60, 0.76, 0.89, 0.96, 1.0]
    rings = []
    n_ring = 22
    for t in y_steps:
        y = y_heel + (y_toe - y_heel) * t
        wf = 0.72 + 0.28 * math.sin(t * math.pi) + 0.15 * smoothstep(0.50, 0.78, t)
        if t > 0.78:
            wf *= max(0.32, 1.0 - ((t - 0.78) / 0.22) ** 2.4 * 0.68)
        rx = w_half * wf
        if t < 0.22:
            top_h = 0.094 + 0.016 * (1.0 - t / 0.22)
        elif t < 0.55:
            top_h = 0.094 - 0.028 * ((t - 0.22) / 0.33)
        else:
            top_h = 0.066 * max(0.46, 1.0 - ((t - 0.55) / 0.45) ** 2.0 * 0.54)
        rocker = 0.010 * max(0.0, (t - 0.76) / 0.24) ** 1.5
        ring = []
        for k in range(n_ring):
            ang = 2.0 * math.pi * k / n_ring
            ca, sa = math.cos(ang), math.sin(ang)
            px = cx + rx * ca
            pz = z_sole + rocker + (0.014 + top_h * (sa ** 0.75) if sa >= 0 else 0.014 * (1.0 + sa * 0.85))
            ring.append(bm.verts.new((px, y, pz)))
        rings.append(ring)

    for r_i in range(len(rings) - 1):
        r0, r1 = rings[r_i], rings[r_i + 1]
        for k in range(n_ring):
            kn = (k + 1) % n_ring
            f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
            is_accent = (r_i <= 1) or (side * math.cos(2 * math.pi * k / n_ring) > 0.65 and r_i in (3, 4, 5))
            f.material_index = mat_accent if is_accent else mat_boots
            f.smooth = True
            for l in f.loops:
                l[uv0].uv = (0.50 if is_accent else 0.16, r_i / len(rings))
                l[uv1].uv = (0.95, 0.95)

    for end_ring, flip in ((rings[0], True), (rings[-1], False)):
        cv = bm.verts.new(sum((v.co for v in end_ring), Vector()) / len(end_ring))
        for k in range(n_ring):
            kn = (k + 1) % n_ring
            f = bm.faces.new((cv, end_ring[kn], end_ring[k]) if flip else (cv, end_ring[k], end_ring[kn]))
            f.material_index = mat_boots
            f.smooth = True
            for l in f.loops:
                l[uv0].uv = (0.16, 0.5)
                l[uv1].uv = (0.95, 0.95)

    # Lay the cross-laces on the actual upper so they follow different foot widths.
    upper = BVHTree.FromBMesh(bm)
    for level in range(4):
        for cross in (-1, 1):
            pts = []
            for step in range(7):
                u = step / 6
                x = cx + cross * (2*u - 1)*.021
                y = y_heel + (y_toe-y_heel) * (.34 + .061*(level+u))
                hit, _, _, _ = upper.ray_cast(Vector((x,y,.20)),Vector((0,0,-1)),.20)
                if hit is not None:
                    pts.append(hit + Vector((0,0,.0018 + .0007 * cross)))
            if len(pts) > 1:
                add_strand_tube(bm, pts, [.0025]*len(pts), 6, mat_accent, uv0)

    for sx, st in ((-0.55, 0.14), (0.55, 0.14), (-0.55, 0.28), (0.55, 0.28), (-0.68, 0.62), (0.68, 0.62), (-0.65, 0.76), (0.65, 0.76), (-0.32, 0.88), (0.32, 0.88)):
        sy = y_heel + (y_toe - y_heel) * st
        px = cx + w_half * sx * 0.78
        ret = bmesh.ops.create_cone(
            bm, cap_ends=True, cap_tris=False, segments=8,
            radius1=0.0085, radius2=0.0055, depth=0.011,
            matrix=Matrix.Translation((px, sy, 0.0055)),
        )
        for v in ret["verts"]:
            for f in v.link_faces:
                f.material_index = mat_accent
                f.smooth = False
                for l in f.loops:
                    l[uv0].uv = (0.5, 0.5)
                    l[uv1].uv = (0.95, 0.95)
    bm.normal_update()
    return bm


# ---------------------------------------------------------------------------
# Smooth Scalp Hair Cap & 3D Hairstyles
# ---------------------------------------------------------------------------
def add_strand_tube(bm: bmesh.types.BMesh, points: list, radii: list, segments: int, mat_idx: int, uv_layer):
    rings = []
    n = len(points)
    for i, (pt, rad) in enumerate(zip(points, radii)):
        tan = (points[1] - points[0]).normalized() if i == 0 else (points[-1] - points[-2]).normalized() if i == n - 1 else (points[i + 1] - points[i - 1]).normalized()
        up = Vector((0, 0, 1)) if abs(tan.z) < 0.9 else Vector((0, 1, 0))
        if i == 0:
            side = tan.cross(up).normalized()
        else:
            side = (side - tan * side.dot(tan)).normalized()
        norm = tan.cross(side).normalized()
        rx, ry = (rad[0], rad[1]) if isinstance(rad, tuple) else (rad, rad * 0.65)
        ring = [bm.verts.new(pt + side * (rx * math.cos(2 * math.pi * k / segments)) + norm * (ry * math.sin(2 * math.pi * k / segments))) for k in range(segments)]
        rings.append((ring, i / max(1, n - 1)))

    for i in range(len(rings) - 1):
        r0, v0 = rings[i]
        r1, v1 = rings[i + 1]
        for k in range(segments):
            kn = (k + 1) % segments
            f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
            f.material_index = mat_idx
            f.smooth = True
            u0, u1 = k / segments, (k + 1) / segments
            for loop, uv in zip(f.loops, ((u0, v0), (u1, v0), (u1, v1), (u0, v1))):
                loop[uv_layer].uv = uv
    for end_ring, v_coord, flip in ((rings[0][0], 0.0, True), (rings[-1][0], 1.0, False)):
        c = bm.verts.new(sum((v.co for v in end_ring), Vector()) / len(end_ring))
        for k in range(segments):
            kn = (k + 1) % segments
            f = bm.faces.new((c, end_ring[kn], end_ring[k]) if flip else (c, end_ring[k], end_ring[kn]))
            f.material_index = mat_idx
            f.smooth = True
            for loop in f.loops:
                loop[uv_layer].uv = (0.5, v_coord)


def build_smooth_scalp_cap(bvh_head: BVHTree, head_center_bl: Vector, mat_hair: int, offset: float = 0.005) -> bmesh.types.BMesh:
    """Create a razor-smooth dome scalp cap strictly above brow/eye line."""
    bm = bmesh.new()
    uv_layer = bm.loops.layers.uv.new("UVMap")
    hc = head_center_bl
    n_ang, n_lat = 64, 16
    rings = []
    for il in range(n_lat):
        t = il / (n_lat - 1)
        ring = []
        for k in range(n_ang):
            a = 2.0 * math.pi * k / n_ang
            ca, sa = math.cos(a), math.sin(a)
            front = max(0.0, -sa)
            back = max(0.0, sa)
            temple = max(0.0, abs(ca) - 0.65)
            # Follow the temples down to the nape.
            lat_start = -0.30 + 0.57 * front - 0.52 * back ** 1.2 + 0.22 * temple
            lat_start -= .12 * math.exp(-((front - .49) / .12) ** 2)
            lat_start += .012 * math.sin(13*a) + .008 * math.sin(21*a)
            lat = lat_start + (math.pi * 0.48 - lat_start) * t
            dir_v = Vector((math.cos(lat) * ca * 0.88, math.cos(lat) * sa * 1.02, math.sin(lat) * 1.05)).normalized()
            origin = hc + dir_v * 0.22
            hit, _, _, _ = bvh_head.ray_cast(origin, -dir_v, 0.24)
            if hit is None:
                hit, _, _, _ = bvh_head.find_nearest(hc + dir_v * 0.09)
            pt = hit + (hit - hc).normalized() * (offset * (.10 + .90 * math.sin(t * math.pi * 0.5)))
            ring.append(bm.verts.new(pt))
        rings.append((ring, t))

    for il in range(n_lat - 1):
        r0, t0 = rings[il]
        r1, t1 = rings[il + 1]
        for k in range(n_ang):
            kn = (k + 1) % n_ang
            f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
            f.material_index = mat_hair
            f.smooth = True
            for l, (u, v) in zip(f.loops, ((k,t0),(k+1,t0),(k+1,t1),(k,t1))):
                l[uv_layer].uv = (u / n_ang, v)
    crown = bm.verts.new(sum((v.co for v in rings[-1][0]), Vector()) / n_ang + Vector((0, 0, 0.002)))
    for k in range(n_ang):
        kn = (k + 1) % n_ang
        f = bm.faces.new((rings[-1][0][k], rings[-1][0][kn], crown))
        f.material_index = mat_hair
        f.smooth = True
        for l in f.loops:
            l[uv_layer].uv = (0.5, 1.0)
    bm.normal_update()
    return bm


def add_brows(bm, bvh, eye, spec):
    uv = bm.loops.layers.uv.active
    for sign in (-1, 1):
        pts, radii = [], []
        for j in range(17):
            t = j / 16
            x = sign * (.012 + .046*t)
            arch = (.005 + .017 * spec["brow"]) * math.sin(math.pi*t)
            z = eye.z + .014 + arch - .004*t**3
            hit, normal, _, _ = bvh.ray_cast(Vector((x,eye.y-.11,z)), Vector((0,1,0)), .18)
            if hit is None:
                continue
            pts.append(hit + normal * .00055)
            thickness = (.0024 if spec["female"] else .0031) * (.40 + .60*math.sin(math.pi*t)**.5) * (1-.88*t**3)
            radii.append((.0012, thickness))
        if len(pts) > 2:
            add_strand_tube(bm, pts, radii, 8, 3, uv)


def build_hair_and_accessory(style: str, accessory: str, bvh_head: BVHTree, head_center_bl: Vector, mat_hair: int, mat_acc: int, eye_center_bl: Vector = None):
    bm = build_smooth_scalp_cap(bvh_head, head_center_bl, mat_hair, offset=0.004 if style == "raspado" else 0.007)
    uv_layer = bm.loops.layers.uv.active
    hc = head_center_bl
    ec = eye_center_bl if eye_center_bl is not None else (hc - Vector((0.0, 0.070, 0.035)))

    def scalp(direction, offset=-.004):
        d = Vector(direction).normalized()
        hit, _, _, _ = bvh_head.ray_cast(hc+d*.22, -d, .24)
        return (hit if hit is not None else hc+d*.09) + d*offset

    if style in ("davi_curls", "cacheado"):
        rng = np.random.default_rng(17)
        count = 238
        for i in range(count):
            az = i * 2.399963 + rng.uniform(-.10,.10)
            front = max(0.0, -math.sin(az))
            back = max(0.0, math.sin(az))
            min_el = 0.02 + 0.30 * front - 0.27 * back
            el = math.asin(math.sin(min_el) + (1-math.sin(min_el)) * (i+.5)/count)
            dir_v = Vector((math.cos(el) * math.cos(az) * 0.88, math.cos(el) * math.sin(az) * 1.0, math.sin(el) * 1.05)).normalized()
            hit, _, _, _ = bvh_head.ray_cast(hc + dir_v * 0.22, -dir_v, 0.24)
            base = (hit if hit else hc + dir_v * 0.09) + dir_v * 0.003
            radius = rng.uniform(.010,.016) * (.67 + .47*smoothstep(0,.55,el-min_el))
            center = base + dir_v * (radius * rng.uniform(.30,.74))
            bunch = bmesh.ops.create_icosphere(bm, subdivisions=2, radius=radius)
            faces = {f for v in bunch["verts"] for f in v.link_faces}
            for v in bunch["verts"]:
                v.co *= rng.uniform(.83,1.16)
                v.co += dir_v * (.34 * v.co.dot(dir_v)) + center
            for f in faces:
                f.material_index = mat_hair
                f.smooth = True
                for loop in f.loops:
                    p = (loop.vert.co-center) / radius
                    loop[uv_layer].uv = (.5+.35*p.x, .5+.34*p.z)

    elif style in ("theo_sweep", "curto", "ivo_spiky"):
        for i in range(42):
            u = (i / 41.0) * 2.0 - 1.0
            row = i % 4
            # Anchor each lock to the actual skull rather than a fixed horizontal plane.
            direction = Vector((u * 1.25, -1.1 + row * 0.64, 1.0)).normalized()
            hit, _, _, _ = bvh_head.ray_cast(hc + direction * 0.22, -direction, 0.24)
            p0 = (hit if hit is not None else hc + direction * 0.09) - direction * 0.004
            if style == "ivo_spiky":
                height = .034 + .010*math.sin(i*2.73) + .009*(1-u*u)
                p1 = p0 + Vector((u*.010, -.006, height*.62))
                p2 = p0 + Vector((u*.019+.009*math.cos(i), -.025+.01*row, height))
            else:
                volume = 0.012 + 0.016*(1-u*u)
                p1 = p0 + direction*volume + Vector((0.016, -0.005, 0.003))
                p2 = p1 + Vector((0.021, -0.006, -0.015 - 0.016*u))
                p3 = p2 - direction*.012 + Vector((0.002, .003, -.012))
                strand, radii = [], []
                for j in range(9):
                    t = j / 8
                    strand.append(p0*(1-t)**3 + p1*(3*t*(1-t)**2) + p2*(3*t*t*(1-t)) + p3*t**3)
                    taper = 1 - .94*t**2.8
                    radii.append((.019*taper, .012*taper))
                add_strand_tube(bm, strand, radii, 8, mat_hair, uv_layer)
                continue
            add_strand_tube(bm, [p0, p1, p2], [(0.022, 0.013), (0.016, 0.010), (0.001, 0.001)], 8, mat_hair, uv_layer)

    elif style in ("bento_mohawk", "moicano"):
        for i in range(15):
            t = i / 14.0
            ang = -0.35 + t * 2.15
            dir_v = Vector((0.0, -math.cos(ang + 1.15), math.sin(ang + 1.15))).normalized()
            p0 = scalp(dir_v)
            h_len = 0.048 * (1.0 - 0.55 * abs(t - 0.35))
            p1 = p0 + dir_v * (h_len * 0.55) + Vector((0.0, -0.012, 0.010))
            p2 = p0 + dir_v * h_len + Vector((0.0, -0.022, 0.015))
            add_strand_tube(bm, [p0, p1, p2], [(0.020, 0.016), (0.015, 0.012), (0.004, 0.004)], 6, mat_hair, uv_layer)

    elif style in ("luna_ponytail", "coque"):
        anchor = scalp((0, .095, .072), .004)
        ret = bmesh.ops.create_cone(
            bm, cap_ends=True, cap_tris=False, segments=14,
            radius1=0.022, radius2=0.022, depth=0.016,
            matrix=Matrix.Translation(anchor) @ Matrix.Rotation(math.radians(58), 4, "X"),
        )
        for v in ret["verts"]:
            for f in v.link_faces:
                f.material_index = mat_acc if style == "luna_ponytail" else mat_hair
                f.smooth = True
                for l in f.loops:
                    l[uv_layer].uv = (0.5, 0.5)
        if style == "coque":
            for k in range(8):
                a = 2 * math.pi * k / 8
                p0 = anchor + Vector((0.018 * math.cos(a), 0.012, 0.018 * math.sin(a)))
                p1 = anchor + Vector((0.026 * math.cos(a + 0.7), 0.028, 0.026 * math.sin(a + 0.7)))
                p2 = anchor + Vector((0.010 * math.cos(a + 1.4), 0.032, 0.010 * math.sin(a + 1.4)))
                add_strand_tube(bm, [p0, p1, p2], [0.016, 0.018, 0.010], 6, mat_hair, uv_layer)
        else:
            # Lush sweeping multi-strand ponytail + clean hairline curls tucked under headband
            for k in range(14):
                ox = ((k % 4) - 1.5) * 0.011
                oz = ((k // 4) - 1.0) * 0.010
                p0 = anchor + Vector((ox * 0.4, 0.004, oz * 0.4))
                p1 = anchor + Vector((ox * 1.2, 0.055, 0.018 + oz))
                p2 = anchor + Vector((ox * 1.6, 0.105, -0.048 + oz))
                p3 = anchor + Vector((ox * 1.3, 0.118, -0.145 + oz))
                p4 = anchor + Vector((ox * 0.8, 0.110, -0.215 + oz))
                add_strand_tube(bm, [p0, p1, p2, p3, p4], [0.015, 0.020, 0.017, 0.011, 0.004], 6, mat_hair, uv_layer)

    elif style == "yumi_bob":
        for k in range(36):
            a = -.60 + (math.pi+1.20)*k/35
            x, y = math.cos(a), math.sin(a)
            pts, widths = [], []
            for j in range(13):
                t = j/12
                r = .028 + .077*math.sin(t*2.05)**.76
                z = .098 - .195*t**1.55 + .005*math.sin(k*1.71)*t
                pts.append(hc + Vector((x*r*.91, y*r*1.05, z)))
                widths.append((.014-.005*t**5, .012-.008*t**7))
            add_strand_tube(bm,pts,widths,8,mat_hair,uv_layer)
        for k in range(12):
            u = k/11*2-1
            pts = [scalp((.78*u-.16*(1-j/8), -.18-j*.11, 1.0-.078*j-.09*u), .009) for j in range(9)]
            add_strand_tube(bm, pts, [(.012,.008)]*7+[(.009,.006),(.003,.002)], 8, mat_hair, uv_layer)

    elif style == "mel_puffs":
        for side in (-1, 1):
            center = scalp((side*.82,.22,1.08), .022)
            ret = bmesh.ops.create_cone(
                bm, cap_ends=True, cap_tris=False, segments=12,
                radius1=0.028, radius2=0.028, depth=0.012,
                matrix=Matrix.Translation(center - Vector((side * 0.015, 0, 0.015))) @ Matrix.Rotation(math.radians(side * 35), 4, "Y"),
            )
            for v in ret["verts"]:
                for f in v.link_faces:
                    f.material_index = mat_acc
                    f.smooth = True
                    for l in f.loops:
                        l[uv_layer].uv = (0.5, 0.5)
            rng = np.random.default_rng(60 + side)
            for _ in range(22):
                d = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-0.8, 1))).normalized()
                add_strand_tube(bm, [center, center + d * 0.038], [0.020, 0.018], 6, mat_hair, uv_layer)

    elif style == "nico_bun":
        anchor = scalp((0,.045,.115), .002)
        for k in range(8):
            a = 2 * math.pi * k / 8
            p0 = anchor + Vector((0.014 * math.cos(a), 0.014 * math.sin(a), 0.0))
            p1 = anchor + Vector((0.024 * math.cos(a + 0.8), 0.024 * math.sin(a + 0.8), 0.022))
            p2 = anchor + Vector((0.008 * math.cos(a + 1.6), 0.008 * math.sin(a + 1.6), 0.032))
            add_strand_tube(bm, [p0, p1, p2], [0.015, 0.017, 0.010], 6, mat_hair, uv_layer)

    elif style == "lia_locs":
        for k in range(18):
            a = -.52 + (math.pi+1.04)*k/17
            x,y = math.cos(a)*.101,math.sin(a)*.112
            p0 = scalp((x,y,.106))
            p1 = hc + Vector((x,y,.012))
            p2 = hc + Vector((x*.98,y,-.081))
            p3 = hc + Vector((x*.88,y*.90,-.148+.016*math.sin(k*1.8)))
            arc = [p0*(1-t)**2+p1*(2*t*(1-t))+p2*t**2 for t in (0,.2,.4,.6,.8,1)]
            add_strand_tube(bm, arc+[p3], [.013,.013,.012,.012,.011,.010,.007], 8, mat_hair, uv_layer)
            add_strand_tube(bm, [p3.lerp(p2,.24),p3.lerp(p2,.08)], [.010,.009], 8, mat_acc, uv_layer)

    elif style == "sol_braids":
        for side in (-1, 1):
            for k in range(5):
                path = []
                for j in range(16):
                    t = j/15
                    a = .41 + t*(1.88-.20*k)
                    path.append(scalp((side*(.10+.26*k+t*.7), -math.cos(a), math.sin(a)), .006))
                add_strand_tube(bm,path,[.010]*len(path),8,mat_hair,uv_layer)
            root = scalp((side, .24,.40))
            for k in range(3):
                braid, widths = [], []
                for j in range(65):
                    t = j/64
                    a = math.tau*(t*5+k/3)
                    w = .010-.004*t
                    x = .095+.010*math.sin(math.pi*t)-.009*t
                    point = hc+Vector((side*x+w*math.sin(a), .020-.040*t+w*.55*math.sin(2*a), .041-.195*t))
                    braid.append(root.lerp(point,smoothstep(0,.13,t)))
                    widths.append(w)
                add_strand_tube(bm,braid,widths,7,mat_hair,uv_layer)
            tip = hc+Vector((side*.086,-.020,-.154))
            add_strand_tube(bm,[tip,tip-Vector((0,0,.014))],[(.013,.013)]*2,10,mat_acc,uv_layer)
            add_strand_tube(bm,[tip,tip-Vector((0,0,.038))],[.012,.005],8,mat_hair,uv_layer)

    elif style == "ravi_crop":
        rng = np.random.default_rng(55)
        for _ in range(145):
            dx, dy = rng.uniform(-0.065, 0.065), rng.uniform(-0.065, 0.065)
            if dx * dx + dy * dy > 0.068 ** 2:
                continue
            p0 = scalp((dx,dy,.058))
            d = (p0-hc).normalized()
            add_strand_tube(bm, [p0,p0+d*.014,p0+d*.021+Vector((.005,-.004,0))], [.012,.010,.003], 7, mat_hair, uv_layer)

    if accessory in ("headband", "headband_locs"):
        ring, n = [], 32
        for k in range(n):
            a = 2.0 * math.pi * k / n
            ca, sa = math.cos(a), math.sin(a)
            dir_v = Vector((ca * 0.88, sa * 1.02, 0.35 - 0.16 * sa)).normalized()
            hit, _, _, _ = bvh_head.ray_cast(hc + dir_v * 0.22, -dir_v, 0.24)
            base = hit if hit else hc + dir_v * 0.09
            p_lo = base + (base - hc).normalized() * 0.009 - Vector((0, 0, 0.010))
            p_hi = base + (base - hc).normalized() * 0.009 + Vector((0, 0, 0.014))
            ring.append((bm.verts.new(p_lo), bm.verts.new(p_hi)))
        for k in range(n):
            kn = (k + 1) % n
            f = bm.faces.new((ring[k][0], ring[kn][0], ring[kn][1], ring[k][1]))
            f.material_index = mat_acc
            f.smooth = True
            for l in f.loops:
                l[uv_layer].uv = (0.5, 0.5)

    elif accessory == "visor":
        # Continuous wrap-around sport sunglasses/shield clear of nose bridge, with sleek brow bar & temple arms
        n = 28
        pts_lo, pts_hi = [], []
        for k in range(n):
            u = k / (n - 1)
            a = -0.92 + 1.84 * u
            ca, sa = math.cos(a), math.sin(a)
            nose_arch = 0.008 * math.exp(-(a / 0.16) ** 2)
            outer_round = 0.009 * (abs(a) / 0.92) ** 3
            px = 0.078 * sa
            py = ec.y - 0.036 + 0.046 * (1.0 - ca)
            z_lo = ec.z - 0.015 + nose_arch + outer_round
            z_hi = ec.z + 0.010 - 0.004 * (abs(a) / 0.92) ** 3
            pts_lo.append(bm.verts.new(Vector((px, py, z_lo))))
            pts_hi.append(bm.verts.new(Vector((px, py + 0.002, z_hi))))
        for k in range(n - 1):
            f = bm.faces.new((pts_lo[k], pts_lo[k + 1], pts_hi[k + 1], pts_hi[k]))
            f.material_index = mat_acc
            f.smooth = True
            for l in f.loops:
                l[uv_layer].uv = (0.5, 0.5)
        # Sleek continuous upper rim + curved temple arms over ears
        brow_pts = [v.co + Vector((0.0, 0.001, 0.002)) for v in pts_hi]
        add_strand_tube(bm, brow_pts, [0.0028] * len(brow_pts), 6, mat_acc, uv_layer)
        for side in (-1, 1):
            p_edge = brow_pts[-1] if side > 0 else brow_pts[0]
            p_mid = Vector((side * 0.077, ec.y + 0.014, ec.z + 0.009))
            p_end = Vector((side * 0.073, hc.y + 0.026, ec.z - 0.001))
            add_strand_tube(bm, [p_edge, p_mid, p_end], [0.0032, 0.0028, 0.0022], 6, mat_acc, uv_layer)

    elif accessory == "beanie":
        n_ang, n_z = 28, 9
        rings = []
        for iz in range(n_z):
            t = iz / (n_z - 1)
            r_scale = (math.cos(t * math.pi * 0.48) ** 0.72) * (1.07 if iz <= 1 else 1.0)
            z = ec.z + 0.018 + 0.115 * math.sin(t * math.pi * 0.5)
            ring = [bm.verts.new(Vector((math.cos(2 * math.pi * k / n_ang) * 0.088 * r_scale, hc.y + math.sin(2 * math.pi * k / n_ang) * 0.102 * r_scale, z - 0.022 * math.sin(2 * math.pi * k / n_ang) * (1 - t)))) for k in range(n_ang)]
            rings.append(ring)
        for iz in range(n_z - 1):
            for k in range(n_ang):
                kn = (k + 1) % n_ang
                f = bm.faces.new((rings[iz][k], rings[iz][kn], rings[iz + 1][kn], rings[iz + 1][k]))
                f.material_index = mat_acc if iz in (0, 2) else mat_hair
                f.smooth = True
                for l in f.loops:
                    l[uv_layer].uv = (k / n_ang, iz / n_z)
        top_v = bm.verts.new(Vector((0.0, hc.y, ec.z + 0.140)))
        for k in range(n_ang):
            kn = (k + 1) % n_ang
            f = bm.faces.new((rings[-1][k], rings[-1][kn], top_v))
            f.material_index = mat_hair
            f.smooth = True
            for l in f.loops:
                l[uv_layer].uv = (0.5, 1.0)
        bmesh.ops.create_icosphere(bm, subdivisions=2, radius=0.025, matrix=Matrix.Translation(Vector((0.0, hc.y + 0.012, ec.z + 0.155))))
        for f in bm.faces:
            if (f.calc_center_median() - Vector((0.0, hc.y + 0.012, ec.z + 0.155))).length < 0.03:
                f.material_index = mat_acc
                f.smooth = True
                for l in f.loops:
                    l[uv_layer].uv = (0.5, 0.5)

    elif accessory == "beard":
        # Smooth contoured goatee & mustache tapered flush into the chin skin (no overhanging corners)
        nx_g, nz_g = 15, 7
        grid = []
        for iz in range(nz_g):
            tz = iz / (nz_g - 1)
            row = []
            for ix in range(nx_g):
                tx = (ix / (nx_g - 1)) * 2.0 - 1.0
                # Elliptical chin perimeter: narrow rounded bottom at chin tip, wider at mouth corners
                z = ec.z - 0.120 + 0.044 * tz + 0.010 * (tx * tx) * (1.0 - tz)
                x = tx * (0.028 * math.sqrt(max(0.15, 1.0 - (tx * 0.3) ** 2)) + 0.008 * tz)
                ray_o = Vector((x * 1.15, ec.y - 0.12, z - 0.004))
                ray_d = Vector((-x * 0.55, 1.0, 0.15 * (1.0 - tz))).normalized()
                hit, nrm, _, _ = bvh_head.ray_cast(ray_o, ray_d, 0.18)
                if hit is None:
                    hit, nrm, _, _ = bvh_head.ray_cast(Vector((0.0, ec.y - 0.12, z)), Vector((0.0, 1.0, 0.0)), 0.18)
                if hit is None:
                    hit = Vector((x, ec.y - 0.016, z))
                    nrm = Vector((x * 6.0, -1.0, -0.2)).normalized()
                edge_fade = max(0.0, 1.0 - tx * tx) * math.sin(math.pi * max(0.04, min(0.96, tz)))
                offset = 0.0003 + 0.0024 * math.sqrt(max(0.0, edge_fade))
                row.append(bm.verts.new(hit + nrm * offset))
            grid.append(row)
        for iz in range(nz_g - 1):
            for ix in range(nx_g - 1):
                f = bm.faces.new((grid[iz][ix], grid[iz][ix + 1], grid[iz + 1][ix + 1], grid[iz + 1][ix]))
                f.material_index = mat_hair
                f.smooth = True
                for l in f.loops:
                    l[uv_layer].uv = (ix / (nx_g - 1), iz / (nz_g - 1))
        # Tapered mustache conformed onto upper lip
        m_rows = [[], []]
        for ix in range(13):
            tx = (ix / 12.0) * 2.0 - 1.0
            x = tx * 0.032
            edge_fade = max(0.0, 1.0 - tx * tx)
            for r_i, dz in enumerate((-0.055, -0.062)):
                z = ec.z + dz - 0.006 * (tx * tx)
                hit, nrm, _, _ = bvh_head.ray_cast(Vector((x, ec.y - 0.12, z)), Vector((-x * 0.35, 1.0, 0.0)).normalized(), 0.18)
                pt = (hit + nrm * (0.0003 + 0.0020 * edge_fade)) if hit else Vector((x, ec.y - 0.025, z))
                m_rows[r_i].append(bm.verts.new(pt))
        for ix in range(12):
            f = bm.faces.new((m_rows[0][ix], m_rows[0][ix + 1], m_rows[1][ix + 1], m_rows[1][ix]))
            f.material_index = mat_hair
            f.smooth = True
            for l in f.loops:
                l[uv_layer].uv = (ix / 12.0, 0.5)

    bm.normal_update()
    return bm


# ---------------------------------------------------------------------------
# Assemble Complete Rigged Athlete Mesh & Export FBX
# ---------------------------------------------------------------------------
def create_preview_material(slot: str, spec: dict, team: int = 0):
    mat = bpy.data.materials.new(f"M_{spec['name']}_{slot}")
    mat.use_nodes = True
    bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    idx = max(0, spec["id"])
    skin_hex, hair_hex, acc_hex = ROSTER_COLORS[idx]
    skin_col = hex_to_linear(skin_hex)
    hair_col = hex_to_linear(hair_hex)
    acc_col = hex_to_linear(acc_hex)
    team_col = hex_to_linear("2086ff" if team == 0 else "ff4938")

    if slot == "Skin":
        bsdf.inputs["Base Color"].default_value = (*skin_col, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.48
        tex_path = TEX_DIR / "T_Fut_Skin_Albedo.png"
        if tex_path.exists():
            t = mat.node_tree.nodes.new("ShaderNodeTexImage")
            t.image = bpy.data.images.load(str(tex_path), check_existing=True)
            mul = mat.node_tree.nodes.new("ShaderNodeMix")
            mul.data_type = "RGBA"
            mul.blend_type = "MULTIPLY"
            mul.inputs["Factor"].default_value = 1.0
            mul.inputs[7].default_value = (*skin_col, 1.0)
            mat.node_tree.links.new(t.outputs["Color"], mul.inputs[6])
            mat.node_tree.links.new(mul.outputs[2], bsdf.inputs["Base Color"])
    elif slot == "Eye":
        bsdf.inputs["Base Color"].default_value = (*spec["eye_rgb"], 1.0)
        bsdf.inputs["Roughness"].default_value = 0.16
        bsdf.inputs["Specular IOR Level"].default_value = 0.35
        tex_path = TEX_DIR / "T_Fut_Eye_Albedo.png"
        if tex_path.exists():
            t = mat.node_tree.nodes.new("ShaderNodeTexImage")
            t.image = bpy.data.images.load(str(tex_path), check_existing=True)
            tint = mat.node_tree.nodes.new("ShaderNodeMix")
            t.image.alpha_mode = "CHANNEL_PACKED"
            tint.data_type = "RGBA"
            tint.blend_type = "MULTIPLY"
            tint.inputs["Factor"].default_value = 1.0
            tint.inputs[7].default_value = (*spec["eye_rgb"], 1.0)
            mat.node_tree.links.new(t.outputs["Color"], tint.inputs[6])
            blend = mat.node_tree.nodes.new("ShaderNodeMix")
            blend.data_type = "RGBA"
            mat.node_tree.links.new(t.outputs["Alpha"], blend.inputs["Factor"])
            mat.node_tree.links.new(t.outputs["Color"], blend.inputs[6])
            mat.node_tree.links.new(tint.outputs[2], blend.inputs[7])
            mat.node_tree.links.new(blend.outputs[2], bsdf.inputs["Base Color"])
    elif slot == "Mouth":
        bsdf.inputs["Base Color"].default_value = (0.04, 0.025, 0.025, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.45
    elif slot == "Hair":
        bsdf.inputs["Base Color"].default_value = (*hair_col, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.72
    elif slot == "KitJersey":
        bsdf.inputs["Base Color"].default_value = (*team_col, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.65
    elif slot == "KitShorts":
        bsdf.inputs["Base Color"].default_value = (0.025, 0.04, 0.08, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.65
    elif slot == "KitSocks":
        bsdf.inputs["Base Color"].default_value = (0.85, 0.88, 0.92, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.72
    elif slot == "Boots":
        bsdf.inputs["Base Color"].default_value = (0.03, 0.035, 0.045, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.28
    elif slot == "Accessory":
        bsdf.inputs["Base Color"].default_value = (*acc_col, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.35
    mat.diffuse_color = bsdf.inputs["Base Color"].default_value
    return mat


def build_and_export_athlete(spec: dict, base_verts, base_uvs, base_faces, base_groups, ue_weights, preview_team=0):
    arm = load_manny_template()
    morphed_mh = [morph_vertex_mh(v, spec) for v in base_verts]
    aligned_bl = align_mh_mesh_to_manny_pose(morphed_mh, ue_weights, base_groups, arm)

    bm_body = bmesh.new()
    uv_body = bm_body.loops.layers.uv.new("UVMap")
    uv_body_num = bm_body.loops.layers.uv.new("UVMap_Number")
    body_vmap = {}
    wanted_groups = {
        "body", "helper-l-eye", "helper-r-eye",
        "helper-upper-teeth", "helper-lower-teeth",
    }
    for grp, pts in base_faces:
        if grp not in wanted_groups:
            continue
        fverts = []
        for vi, _ in pts:
            if vi not in body_vmap:
                body_vmap[vi] = bm_body.verts.new(aligned_bl[vi])
            fverts.append(body_vmap[vi])
        if len(set(fverts)) < 3:
            continue
        try:
            f = bm_body.faces.new(fverts)
            f.smooth = True
            for l in f.loops:
                l[uv_body_num].uv = (0.95, 0.95)
            if grp == "body":
                f.material_index = 0
                for loop, (_, ti) in zip(f.loops, pts):
                    loop[uv_body].uv = base_uvs[ti]
            elif grp in ("helper-l-eye", "helper-r-eye"):
                f.material_index = 1
                eye_pts = [aligned_bl[i] for i in base_groups[grp]]
                ec = sum(eye_pts, Vector()) / len(eye_pts) + Vector((0.0, 0.0, 0.0022))
                erad = 0.0145
                for loop in f.loops:
                    d = loop.vert.co - ec
                    loop[uv_body].uv = (0.5 + d.x / (erad * 2.05), 0.5 + d.z / (erad * 2.05))
            else:
                f.material_index = 2
                for loop in f.loops:
                    loop[uv_body].uv = (0.5, 0.5)
        except ValueError:
            pass
    bm_body.normal_update()

    # Build BVH of complete body BEFORE deleting hidden triangles!
    bvh_body = BVHTree.FromBMesh(bm_body)

    # Compute true anatomical landmarks from morphed & aligned body vertices!
    eye_pts = [aligned_bl[i] for i in base_groups["helper-l-eye"] | base_groups["helper-r-eye"]]
    eye_center = sum(eye_pts, Vector()) / len(eye_pts)
    head_max_z = max(p.z for p in aligned_bl)
    pelvis_z = (arm.matrix_world @ arm.data.bones["pelvis"].head_local).z
    neck_z = (arm.matrix_world @ arm.data.bones["neck_01"].head_local).z
    thigh_z = (arm.matrix_world @ arm.data.bones["thigh_l"].head_local).z
    calf_z = (arm.matrix_world @ arm.data.bones["calf_l"].head_local).z

    # Also build BVH of head only (for smooth scalp raycast!)
    bm_head_only = bm_body.copy()
    non_head = [f for f in bm_head_only.faces if f.calc_center_median().z < eye_center.z - 0.14]
    bmesh.ops.delete(bm_head_only, geom=non_head, context="FACES")
    bvh_head = BVHTree.FromBMesh(bm_head_only)
    bm_head_only.free()

    # Generate tailored smooth sportswear
    bm_jersey = make_smooth_jersey(bm_body, arm, pelvis_z, neck_z, mat_jersey=4, mat_acc=8)
    bm_shorts = make_smooth_shorts(bvh_body, arm, mat_shorts=5, mat_acc=8)
    bm_socks = make_smooth_socks(bvh_body, arm, mat_socks=6, mat_acc=8)
    l_foot_vs = [v.co for v in bm_body.verts if v.co.x > 0.03 and v.co.z < 0.115]
    r_foot_vs = [v.co for v in bm_body.verts if v.co.x < -0.03 and v.co.z < 0.115]
    bm_boot_l = make_football_cleat(1, l_foot_vs, mat_boots=7, mat_accent=8)
    bm_boot_r = make_football_cleat(-1, r_foot_vs, mat_boots=7, mat_accent=8)

    # Wait: remove tiny blue jersey poke-through at crotch by tightening shorts bridge slightly
    to_del = []
    for f in bm_body.faces:
        if f.material_index != 0:
            continue
        c = f.calc_center_median()
        in_j = (pelvis_z + 0.01) < c.z < (neck_z - 0.09) and abs(c.x) < 0.21
        in_s = (0.5 * (thigh_z + calf_z) + 0.09) < c.z < (pelvis_z + 0.005) and abs(c.x) < 0.20
        in_k = c.z < (calf_z - 0.11)
        if in_j or in_s or in_k:
            to_del.append(f)
    bmesh.ops.delete(bm_body, geom=to_del, context="FACES")

    head_pos = arm.matrix_world @ arm.data.bones["head"].head_local
    # Center hair sphere cleanly inside cranium relative to actual morphed eye & crown height!
    head_center = Vector((0.0, eye_center.y + 0.072, eye_center.z + 0.30 * (head_max_z - eye_center.z)))
    bm_hair = None
    if spec["hair_style"] != "none":
        bm_hair = build_hair_and_accessory(spec["hair_style"], spec["accessory"], bvh_head, head_center, mat_hair=3, mat_acc=8, eye_center_bl=eye_center)
    else:
        bm_hair = bmesh.new()
        bm_hair.loops.layers.uv.new("UVMap")
    add_brows(bm_hair, bvh_head, eye_center, spec)
    if bm_hair.faces:
        uv_h1 = bm_hair.loops.layers.uv.new("UVMap_Number")
        for f in bm_hair.faces:
            for l in f.loops:
                l[uv_h1].uv = (0.95, 0.95)

    part_specs = [
        ("Body", bm_body), ("Jersey", bm_jersey), ("Shorts", bm_shorts),
        ("Socks", bm_socks), ("BootL", bm_boot_l), ("BootR", bm_boot_r),
    ]
    if bm_hair is not None:
        part_specs.append(("Hair", bm_hair))

    # Build the 9 materials ONCE and attach to EVERY sub-object BEFORE join() so material_index stays intact!
    shared_mats = [create_preview_material(slot, spec, team=preview_team) for slot in MATERIAL_SLOTS]

    kd = KDTree(len(aligned_bl))
    for i, co in enumerate(aligned_bl):
        kd.insert(co, i)
    kd.balance()

    mesh_objs = []
    for p_name, bmesh_part in part_specs:
        m = bpy.data.meshes.new(f"{spec['name']}_{p_name}")
        bmesh_part.to_mesh(m)
        bmesh_part.free()
        for mat in shared_mats:
            m.materials.append(mat)
        obj = bpy.data.objects.new(f"{spec['name']}_{p_name}", m)
        bpy.context.collection.objects.link(obj)

        vgroups = {}
        def add_w(vi, bname, w):
            if bname not in vgroups:
                vgroups[bname] = obj.vertex_groups.new(name=bname)
            vgroups[bname].add([vi], w, "ADD")

        if p_name == "Hair":
            for v in m.vertices:
                drop = max(0.0, min(1.0, (head_pos.z - 0.02 - v.co.z) / 0.14))
                if drop > 0.05:
                    add_w(v.index, "head", 1.0 - 0.55 * drop)
                    add_w(v.index, "neck_02", 0.35 * drop)
                    add_w(v.index, "spine_05", 0.20 * drop)
                else:
                    add_w(v.index, "head", 1.0)
        elif p_name in ("BootL", "BootR"):
            side = "_l" if p_name == "BootL" else "_r"
            ball_y = (arm.matrix_world @ arm.data.bones["ball" + side].head_local).y
            for v in m.vertices:
                t_toe = smoothstep(ball_y + 0.04, ball_y - 0.04, v.co.y)
                if t_toe > 0.01:
                    add_w(v.index, "ball" + side, t_toe)
                if 1.0 - t_toe > 0.01:
                    add_w(v.index, "foot" + side, 1.0 - t_toe)
        else:
            for v in m.vertices:
                hits = kd.find_n(v.co, 1 if p_name == "Body" else 3)
                accum, w_sum = {}, 0.0
                for _, orig_i, dist in hits:
                    inv_d = 1.0 / max(1e-4, dist + 0.002)
                    w_sum += inv_d
                    for bname, bw in ue_weights[orig_i].items():
                        accum[bname] = accum.get(bname, 0.0) + bw * inv_d
                items = sorted(((b, val / w_sum) for b, val in accum.items()), key=lambda kv: -kv[1])[:4]
                tot = sum(val for _, val in items)
                for bname, bw in items:
                    add_w(v.index, bname, bw / tot)
        mesh_objs.append(obj)

    bpy.ops.object.select_all(action="DESELECT")
    for obj in mesh_objs:
        obj.select_set(True)
    main_obj = mesh_objs[0]
    bpy.context.view_layer.objects.active = main_obj
    bpy.ops.object.join()
    main_obj.name = f"SKM_Fut_{spec['id']:02d}_{spec['name']}" if spec["id"] >= 0 else "SKM_Fut_Custom"
    main_obj.data.name = main_obj.name

    # Convert to native Unreal centimeter units (100x, scale=1, FBX_SCALE_NONE) so
    # RefSkeleton, InvBind, sockets and AS_Fut animations match SK_Mannequin 1:1.
    bpy.context.scene.unit_settings.system = "METRIC"
    bpy.context.scene.unit_settings.scale_length = 0.01
    arm.scale = (100.0, 100.0, 100.0)
    main_obj.scale = (100.0, 100.0, 100.0)
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    main_obj.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)

    main_obj.parent = arm
    mod = main_obj.modifiers.new("Armature", "ARMATURE")
    mod.object = arm

    fbx_name = f"SKM_Fut_{spec['id']:02d}_{spec['name']}.fbx" if spec["id"] >= 0 else "SKM_Fut_Custom.fbx"
    fbx_path = OUT_DIR / fbx_name
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    main_obj.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(
        filepath=str(fbx_path),
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        add_leaf_bones=False,
        use_mesh_modifiers=False,
        bake_space_transform=False,
        global_scale=1.0,
        apply_scale_options="FBX_SCALE_NONE",
        mesh_smooth_type="FACE",
    )
    print(f"Exported {fbx_name}: {len(main_obj.data.vertices)} verts, {len(main_obj.data.polygons)} polys")
    if "--blend" in sys.argv:
        source = ROOT / "Blender"
        source.mkdir(exist_ok=True)
        arm.hide_set(True)
        for area in bpy.context.screen.areas:
            if area.type == "VIEW_3D":
                space = area.spaces.active
                space.overlay.show_overlays = False
                space.shading.color_type = "MATERIAL"
                space.region_3d.view_location = (0,0,94)
                space.region_3d.view_distance = 305
                space.region_3d.view_rotation = Vector((-.27,1,-.06)).to_track_quat("-Z","Y")
        bpy.context.view_layer.objects.active = main_obj
        bpy.context.scene.render.engine = "BLENDER_EEVEE"
        for material in main_obj.data.materials:
            for node in material.node_tree.nodes:
                if node.type == "TEX_IMAGE" and node.image and not node.image.packed_file:
                    node.image.pack()
        bpy.context.preferences.filepaths.save_version = 0
        bpy.ops.wm.save_as_mainfile(filepath=str(source / (main_obj.name + ".blend")), copy=True)
        arm.hide_set(False)
    return arm, main_obj


def export_modular_custom_hairs(base_verts, base_uvs, base_faces, base_groups, ue_weights):
    arm = load_manny_template()
    morphed_mh = [morph_vertex_mh(v, CUSTOM_SPEC) for v in base_verts]
    aligned_bl = align_mh_mesh_to_manny_pose(morphed_mh, ue_weights, base_groups, arm)

    bm_body = bmesh.new()
    bmap = {}
    for grp, pts in base_faces:
        if grp != "body":
            continue
        fvs = [bmap.setdefault(vi, bm_body.verts.new(aligned_bl[vi])) for vi, _ in pts]
        if len(set(fvs)) >= 3:
            try:
                f = bm_body.faces.new(fvs)
                f.smooth = True
            except ValueError:
                pass
    bm_body.normal_update()
    non_head = [f for f in bm_body.faces if f.calc_center_median().z < 1.48]
    bmesh.ops.delete(bm_body, geom=non_head, context="FACES")
    bvh_head = BVHTree.FromBMesh(bm_body)
    bm_body.free()

    eye_pts = [aligned_bl[i] for i in base_groups["helper-l-eye"] | base_groups["helper-r-eye"]]
    eye_center = sum(eye_pts, Vector()) / len(eye_pts)
    head_max_z = max(p.z for p in aligned_bl)
    head_pos = arm.matrix_world @ arm.data.bones["head"].head_local
    head_center = Vector((0.0, eye_center.y + 0.072, eye_center.z + 0.30 * (head_max_z - eye_center.z)))
    styles = ["raspado", "curto", "cacheado", "moicano", "coque"]

    for idx, st in enumerate(styles):
        bm_h = build_hair_and_accessory(st, None, bvh_head, head_center, mat_hair=0, mat_acc=1, eye_center_bl=eye_center)
        for v in bm_h.verts:
            v.co -= head_pos
        bm_h.normal_update()
        mesh = bpy.data.meshes.new(f"SM_Fut_Hair_{idx}")
        bm_h.to_mesh(mesh)
        bm_h.free()
        mesh.materials.append(bpy.data.materials.new("Hair"))
        mesh.materials.append(bpy.data.materials.new("Accessory"))
        obj = bpy.data.objects.new(f"SM_Fut_Hair_{idx}", mesh)
        bpy.context.collection.objects.link(obj)

        bpy.ops.object.select_all(action="DESELECT")
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        fbx_path = OUT_DIR / f"SM_Fut_Hair_{idx}.fbx"
        bpy.ops.export_scene.fbx(
            filepath=str(fbx_path),
            use_selection=True,
            object_types={"MESH"},
            bake_space_transform=True,
            apply_scale_options="FBX_SCALE_UNITS",
            mesh_smooth_type="FACE",
        )
        bpy.data.objects.remove(obj, do_unlink=True)
        print(f"Exported SM_Fut_Hair_{idx}.fbx ({st})")


def render_preview(arm, main_obj, filename: str, close_face: bool = False):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 6
    scene.cycles.use_denoising = True
    scene.render.resolution_x = 640
    scene.render.resolution_y = 640
    # The exported skeleton is in centimetres. Put only the preview in metres.
    arm.scale = (0.01,) * 3
    for obj in list(scene.objects):
        if obj.type in {"LIGHT", "CAMERA"}:
            bpy.data.objects.remove(obj, do_unlink=True)
    scene.world = bpy.data.worlds.new("W")
    scene.world.use_nodes = True
    bg = next(n for n in scene.world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs[0].default_value = (0.14, 0.18, 0.24, 1.0)
    bg.inputs[1].default_value = 0.8

    for name, loc, rot, energy, color in (
        ("Key", (1.6, -2.4, 2.4), (math.radians(55), 0, math.radians(35)), 220, (1.0, 0.95, 0.9)),
        ("Fill", (-2.0, -1.8, 1.6), (math.radians(65), 0, math.radians(-45)), 90, (0.7, 0.85, 1.0)),
        ("Rim", (0.2, 2.2, 2.2), (math.radians(120), 0, 0), 160, (0.9, 0.95, 1.0)),
    ):
        ld = bpy.data.lights.new(name, "AREA")
        ld.energy, ld.color, ld.size = energy, color, 1.6
        lo = bpy.data.objects.new(name, ld)
        lo.location, lo.rotation_euler = loc, rot
        scene.collection.objects.link(lo)

    cam_data = bpy.data.cameras.new("Cam")
    cam = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam

    if close_face:
        target, cam.location, cam_data.lens = Vector((0.0, 0.0, 1.67)), Vector((0.22, -0.88, 1.71)), 62
    else:
        target, cam.location, cam_data.lens = Vector((0.0, 0.0, 0.92)), Vector((0.95, -2.55, 1.15)), 45
    cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = str(PREVIEW_DIR / filename)
    bpy.ops.render.render(write_still=True)


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    preview_only = "--preview-only" in argv
    only_ids = None
    if "--only" in argv:
        idx = argv.index("--only")
        only_ids = {int(x) for x in argv[idx + 1].split(",")}

    verts, uvs, faces, groups, mh_weights = load_makehuman_base()
    ue_weights = build_ue_vertex_weights(mh_weights, len(verts))

    if not (TEX_DIR / "T_Fut_Skin_Albedo.png").exists() or "--regen-tex" in argv or preview_only:
        generate_skin_textures(verts, uvs, faces, groups)
        generate_eye_textures()
        generate_hair_and_fabric_textures()

    specs = [s for s in ROSTER_SPECS if (only_ids is None or s["id"] in only_ids)]
    if preview_only and only_ids is None:
        specs = [ROSTER_SPECS[0], ROSTER_SPECS[2]]

    for s in specs:
        arm, obj = build_and_export_athlete(s, verts, uvs, faces, groups, ue_weights, preview_team=s["id"] % 2)
        if "--skip-preview" not in argv:
            render_preview(arm, obj, f"preview_{s['id']:02d}_{s['name']}.png", close_face=False)
            render_preview(arm, obj, f"face_{s['id']:02d}_{s['name']}.png", close_face=True)

    if not preview_only and only_ids is None:
        build_and_export_athlete(CUSTOM_SPEC, verts, uvs, faces, groups, ue_weights, preview_team=0)
        export_modular_custom_hairs(verts, uvs, faces, groups, ue_weights)

    print("generate_players.py DONE")


if __name__ == "__main__":
    main()
