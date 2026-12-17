"""Generate football-specific skeletal animations on SK_Mannequin (Manny.fbx rig) in Blender 5.3.

Run headless:
  "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b -P Tools/Players/generate_animations.py
"""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Euler, Matrix, Quaternion, Vector

ROOT = Path(__file__).resolve().parent
PROJECT_ROOT = ROOT.parent.parent
ANIM_DIR = PROJECT_ROOT / "Tools" / "EditorMigration" / "Sources" / "Animations"
PREVIEW_DIR = PROJECT_ROOT / "Saved" / "AnimPreviews"

ANIM_DIR.mkdir(parents=True, exist_ok=True)
PREVIEW_DIR.mkdir(parents=True, exist_ok=True)


PELVIS_UNIT_SCALE = 1.0


def load_armature(with_mesh: bool = False, cm_scale: bool = False):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(ROOT / "Manny.fbx"), use_anim=False)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    mesh = next(o for o in bpy.data.objects if o.type == "MESH")
    empty = arm.parent
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    mesh.select_set(True)
    bpy.ops.object.parent_clear(type="CLEAR_KEEP_TRANSFORM")
    if empty:
        bpy.data.objects.remove(empty, do_unlink=True)
    if not with_mesh:
        bpy.data.objects.remove(mesh, do_unlink=True)
        mesh = None
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    if mesh:
        mesh.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if cm_scale:
        bpy.context.scene.unit_settings.system = "METRIC"
        bpy.context.scene.unit_settings.scale_length = 0.01
        arm.scale = (100.0, 100.0, 100.0)
        if mesh:
            mesh.scale = (100.0, 100.0, 100.0)
        bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if mesh:
        mesh.parent = arm
        mod = mesh.modifiers.get("root") or mesh.modifiers.new("Armature", "ARMATURE")
        mod.object = arm
    return arm, mesh


def reset_pose(arm):
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
        pb.location = (0.0, 0.0, 0.0)
        pb.rotation_quaternion = (1.0, 0.0, 0.0, 0.0)
        pb.scale = (1.0, 1.0, 1.0)


def set_bone_anat(arm, bone_name: str, pitch_deg=0.0, roll_deg=0.0, yaw_deg=0.0, loc_world=(0.0, 0.0, 0.0)):
    """Pose bone in parent-carried anatomical space (+X=Left, -Y=Fwd, +Z=Up).
    pitch_deg: negative = swing forward (-Y) / flex hip/shoulder fwd; positive = swing back (+Y) / bend knee back.
    roll_deg: lateral tilt/abduction around Y.
    yaw_deg: twist around Z.
    """
    pb = arm.pose.bones.get(bone_name)
    if not pb:
        return
    pb.rotation_mode = "QUATERNION"
    m_rest = pb.bone.matrix_local.to_3x3()
    q_world = Euler((math.radians(pitch_deg), math.radians(roll_deg), math.radians(yaw_deg)), "XYZ").to_matrix()
    m_local = m_rest.inverted() @ q_world @ m_rest
    pb.rotation_quaternion = m_local.to_quaternion().normalized()
    if any(abs(v) > 1e-6 for v in loc_world):
        pb.location = m_rest.inverted() @ Vector(loc_world)
    else:
        pb.location = Vector((0.0, 0.0, 0.0))


def pose_from_dict(arm, spec: dict):
    """Apply pose dictionary and keyframe all animated bones cleanly."""
    reset_pose(arm)
    for bname, vals in spec.items():
        if bname == "pelvis_loc":
            pb = arm.pose.bones["pelvis"]
            m_rest = pb.bone.matrix_local.to_3x3()
            pb.location = m_rest.inverted() @ (Vector(vals) * PELVIS_UNIT_SCALE)
        else:
            p, r, y = vals if len(vals) == 3 else (vals[0], vals[1], 0.0)
            pb = arm.pose.bones.get(bname)
            if not pb:
                continue
            m_rest = pb.bone.matrix_local.to_3x3()
            q_world = Euler((math.radians(p), math.radians(r), math.radians(y)), "XYZ").to_matrix()
            pb.rotation_quaternion = (m_rest.inverted() @ q_world @ m_rest).to_quaternion().normalized()


ANIM_BONES = [
    "pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05",
    "neck_01", "neck_02", "head",
    "clavicle_l", "upperarm_l", "lowerarm_l", "hand_l",
    "clavicle_r", "upperarm_r", "lowerarm_r", "hand_r",
    "thigh_l", "calf_l", "foot_l", "ball_l",
    "thigh_r", "calf_r", "foot_r", "ball_r",
]


def keyframe_pose(arm, frame: int):
    for bname in ANIM_BONES:
        pb = arm.pose.bones[bname]
        pb.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        if bname == "pelvis":
            pb.keyframe_insert(data_path="location", frame=frame)


def build_clip(arm, name: str, num_frames: int, fps: int, pose_fn, loop: bool = True):
    """Build keyframes for an action and export FBX clip."""
    if arm.animation_data:
        arm.animation_data_clear()
    arm.animation_data_create()
    act = bpy.data.actions.new(name)
    arm.animation_data.action = act

    scene = bpy.context.scene
    scene.render.fps = fps
    scene.frame_start = 1
    scene.frame_end = num_frames

    for f in range(1, num_frames + 1):
        t = (f - 1) / float(num_frames - (0 if loop else 1))
        pose_fn(arm, t)
        keyframe_pose(arm, f)

    # Blender 5+ uses layered channelbags; keyframe_insert defaults to smooth Bezier curves.
    if hasattr(act, "fcurves") and act.fcurves:
        for fc in act.fcurves:
            for kp in fc.keyframe_points:
                kp.interpolation = "BEZIER"
                kp.handle_left_type = "AUTO_CLAMPED"
                kp.handle_right_type = "AUTO_CLAMPED"

    fbx_path = ANIM_DIR / f"{name}.fbx"
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(
        filepath=str(fbx_path),
        use_selection=True,
        object_types={"ARMATURE"},
        add_leaf_bones=False,
        bake_anim=True,
        bake_anim_use_all_bones=True,
        bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=False,
        bake_anim_force_startend_keying=True,
        bake_anim_simplify_factor=0.0,
        global_scale=1.0,
        apply_scale_options="FBX_SCALE_NONE",
    )
    print(f"Exported {name}.fbx ({num_frames} frames @ {fps}fps, {num_frames/fps:.2f}s)")


# ---------------------------------------------------------------------------
# Football Animation Definitions (All angles in world-carried degrees!)
# Remember: -pitch = forward (-Y), +pitch = backward (+Y)
#           +roll on thigh_l/upperarm_l = abduct outward (+X), -roll on _r = abduct outward (-X)!
# ---------------------------------------------------------------------------
def ready_stance_base():
    """Athletic football ready posture (+pitch on spine = fwd lean; +roll on upperarm_l = arm down to side)."""
    return {
        "pelvis_loc": (0.0, 0.0, -0.040),
        "pelvis": (6, 0, 0),
        "spine_02": (5, 0, 0),
        "spine_04": (4, 0, 0),
        "neck_01": (-6, 0, 0),
        "head": (-6, 0, 0),
        "thigh_l": (-15, 5, 4),
        "calf_l": (28, 0, 0),
        "foot_l": (-12, 0, 0),
        "thigh_r": (-15, -5, -4),
        "calf_r": (28, 0, 0),
        "foot_r": (-12, 0, 0),
        "upperarm_l": (-8, 22, 0),
        "lowerarm_l": (-28, 0, 26),
        "upperarm_r": (-8, -22, 0),
        "lowerarm_r": (-28, 0, -26),
    }


def anim_idle(arm, t: float):
    a = 2.0 * math.pi * t
    s = math.sin(a)
    c = math.cos(a)
    d = ready_stance_base()
    d["pelvis_loc"] = (0.012 * s, 0.0, -0.040 + 0.007 * c)
    d["pelvis"] = (6, 1.5 * s, 2.0 * s)
    d["spine_03"] = (3 + 1.5 * c, -1.5 * s, -2.5 * s)
    d["head"] = (-6 - 1.5 * c, 0, -2.0 * s)
    d["thigh_l"] = (-15 - 2 * s, 5, 4)
    d["calf_l"] = (28 + 3 * s, 0, 0)
    d["foot_l"] = (-12 - 1 * s, 0, 0)
    d["thigh_r"] = (-15 + 2 * s, -5, -4)
    d["calf_r"] = (28 - 3 * s, 0, 0)
    d["foot_r"] = (-12 + 1 * s, 0, 0)
    d["upperarm_l"] = (-8 + 3 * s, 22 + 2 * c, 0)
    d["upperarm_r"] = (-8 - 3 * s, -22 - 2 * c, 0)
    pose_from_dict(arm, d)


def anim_run_cycle(arm, t: float, stride_amp: float, knee_amp: float, arm_amp: float, lean: float, sink: float, bounce: float, dribble: bool = False):
    """Realistic athletic gait solver for Walk, Jog, Sprint, Dribble."""
    a = 2.0 * math.pi * t
    sl = math.sin(a)
    sr = math.sin(a + math.pi)
    cl = math.cos(a)
    cr = math.cos(a + math.pi)

    kl_bend = max(0.0, cl) * knee_amp + 14.0
    kr_bend = max(0.0, cr) * knee_amp + 14.0

    d = {
        "pelvis_loc": (0.0, 0.0, sink + bounce * abs(math.cos(a))),
        "pelvis": (lean * 0.35, 2.5 * sl, 5.0 * sl),
        "spine_02": (lean * 0.35, -2.0 * sl, -4.0 * sl),
        "spine_04": (lean * 0.35, 0.0, -5.0 * sl),
        "neck_01": (-lean * 0.45, 0, 0),
        "head": (-lean * 0.40 + (10.0 if dribble else 0.0), 0, 0),
        "thigh_l": (-lean * 0.3 - stride_amp * sl, 2.0, 0),
        "calf_l": (kl_bend, 0, 0),
        "foot_l": (-10.0 - 10.0 * max(0.0, -sl) + 8.0 * max(0.0, cl), 0, 0),
        "thigh_r": (-lean * 0.3 - stride_amp * sr, -2.0, 0),
        "calf_r": (kr_bend, 0, 0),
        "foot_r": (-10.0 - 10.0 * max(0.0, -sr) + 8.0 * max(0.0, cr), 0, 0),
        "upperarm_l": (arm_amp * sl, 18.0 if dribble else 22.0, 0),
        "lowerarm_l": (-46.0 - 12.0 * max(0.0, -sl), 0, 32),
        "upperarm_r": (arm_amp * sr, -18.0 if dribble else -22.0, 0),
        "lowerarm_r": (-46.0 - 12.0 * max(0.0, -sr), 0, -32),
    }
    pose_from_dict(arm, d)


def anim_walk_fwd(arm, t):
    anim_run_cycle(arm, t, stride_amp=22, knee_amp=34, arm_amp=18, lean=5, sink=-0.025, bounce=0.015)


def anim_jog_fwd(arm, t):
    anim_run_cycle(arm, t, stride_amp=36, knee_amp=58, arm_amp=32, lean=13, sink=-0.055, bounce=0.032)


def anim_sprint_fwd(arm, t):
    anim_run_cycle(arm, t, stride_amp=54, knee_amp=78, arm_amp=52, lean=24, sink=-0.080, bounce=0.045)


def anim_dribble_fwd(arm, t):
    anim_run_cycle(arm, t, stride_amp=30, knee_amp=52, arm_amp=28, lean=16, sink=-0.075, bounce=0.025, dribble=True)


def anim_jog_bwd(arm, t):
    a = 2.0 * math.pi * t
    sl = math.sin(a)
    sr = math.sin(a + math.pi)
    d = ready_stance_base()
    d["pelvis_loc"] = (0.0, 0.0, -0.075 + 0.022 * abs(math.cos(a)))
    d["pelvis"] = (4, -2 * sl, -4 * sl)
    d["spine_03"] = (6, 0, 4 * sl)
    d["thigh_l"] = (-10 + 24 * sl, 5, 0)
    d["calf_l"] = (28 + 32 * max(0.0, -math.cos(a)), 0, 0)
    d["thigh_r"] = (-10 + 24 * sr, -5, 0)
    d["calf_r"] = (28 + 32 * max(0.0, math.cos(a)), 0, 0)
    d["upperarm_l"] = (-18 - 18 * sl, 18, 0)
    d["lowerarm_l"] = (-42, 0, 24)
    d["upperarm_r"] = (-18 - 18 * sr, -18, 0)
    d["lowerarm_r"] = (-42, 0, -24)
    pose_from_dict(arm, d)


def anim_strafe(arm, t: float, left_dir: float):
    a = 2.0 * math.pi * t
    s = math.sin(a)
    c = math.cos(a)
    d = ready_stance_base()
    d["pelvis_loc"] = (0.025 * left_dir * s, 0.0, -0.085 + 0.025 * abs(c))
    d["pelvis"] = (8, 5 * left_dir, 4 * s)
    d["spine_03"] = (8, -4 * left_dir, -4 * s)
    d["thigh_l"] = (-20 - 8 * s, 10 + 12 * max(0.0, s * left_dir), 0)
    d["calf_l"] = (38 + 20 * max(0.0, c), 0, 0)
    d["thigh_r"] = (-20 + 8 * s, -10 - 12 * max(0.0, -s * left_dir), 0)
    d["calf_r"] = (38 + 20 * max(0.0, -c), 0, 0)
    d["upperarm_l"] = (-18, 10 + 6 * s, 0)
    d["lowerarm_l"] = (-45, 0, 24)
    d["upperarm_r"] = (-18, -10 - 6 * s, 0)
    d["lowerarm_r"] = (-45, 0, -24)
    pose_from_dict(arm, d)


def anim_jog_left(arm, t):
    anim_strafe(arm, t, 1.0)


def anim_jog_right(arm, t):
    anim_strafe(arm, t, -1.0)


def anim_jump(arm, t: float):
    apex = math.sin(math.pi * min(1.0, t))
    d = {
        "pelvis_loc": (0.0, 0.0, -0.08 + 0.14 * apex),
        "pelvis": (8 - 12 * apex, 0, 0),
        "spine_03": (8 - 14 * apex, 0, 0),
        "head": (-6 + 10 * apex, 0, 0),
        "thigh_l": (-22 - 24 * apex, 6, 0),
        "calf_l": (36 + 38 * apex, 0, 0),
        "foot_l": (-14 + 18 * apex, 0, 0),
        "thigh_r": (-18 - 36 * apex, -6, 0),
        "calf_r": (32 + 46 * apex, 0, 0),
        "foot_r": (-14 + 22 * apex, 0, 0),
        "upperarm_l": (-25 - 35 * apex, -8 * apex + 16, 0),
        "lowerarm_l": (-42, 0, 22),
        "upperarm_r": (-25 - 35 * apex, 8 * apex - 16, 0),
        "lowerarm_r": (-42, 0, -22),
    }
    pose_from_dict(arm, d)


def anim_kick_charge(arm, t: float):
    """Coiled shooting backswing (holdable while charging)."""
    breathe = math.sin(2.0 * math.pi * t)
    d = {
        "pelvis_loc": (0.03, 0.02, -0.075),
        "pelvis": (6, -5, -18),
        "spine_02": (6, -4, -10),
        "spine_04": (4, 6, 12),
        "head": (-8, 0, 16),
        "thigh_l": (-24, 8, 6),
        "calf_l": (34, 0, 0),
        "foot_l": (-10, 0, 0),
        "thigh_r": (38 + 4 * breathe, -8, -8),
        "calf_r": (86 + 4 * breathe, 0, 0),
        "foot_r": (20, 0, 0),
        "upperarm_l": (-34, -10, 20),
        "lowerarm_l": (-25, 0, 18),
        "upperarm_r": (26, -10, -10),
        "lowerarm_r": (-35, 0, -22),
    }
    pose_from_dict(arm, d)


def anim_kick_strike(arm, t: float):
    """Explosive laces strike (t=0..0.22 impact whip, t=0.22..1.0 high follow-through & settle)."""
    if t < 0.22:
        u = t / 0.22
        u_s = u * u * (3 - 2 * u)
        pel_yaw = -18 + 42 * u_s
        sp_yaw = 12 - 32 * u_s
        tr_pitch = 38 - 116 * u_s
        cr_bend = 86 - 78 * u_s
        ar_l = (-34 + 62 * u_s, 14, 15)
        ar_r = (26 - 74 * u_s, -14, -15)
        lean_back = -14 * u_s
    elif t < 0.55:
        u = (t - 0.22) / 0.33
        u_s = math.sin(u * math.pi * 0.5)
        pel_yaw = 24 - 8 * u_s
        sp_yaw = -20 + 4 * u_s
        tr_pitch = -78 - 14 * u_s
        cr_bend = 8 + 14 * u_s
        ar_l = (28, 16, 15)
        ar_r = (-48, -16, -15)
        lean_back = -14 - 4 * u_s
    else:
        u = (t - 0.55) / 0.45
        u_s = u * u * (3 - 2 * u)
        pel_yaw = 16 * (1 - u_s)
        sp_yaw = -16 * (1 - u_s)
        tr_pitch = -92 * (1 - u_s) - 15 * u_s
        cr_bend = 22 + 6 * u_s
        ar_l = (28 * (1 - u_s) - 8 * u_s, 16 + 6 * u_s, 15)
        ar_r = (-48 * (1 - u_s) - 8 * u_s, -16 - 6 * u_s, -15)
        lean_back = -18 * (1 - u_s)

    d = {
        "pelvis_loc": (0.02, 0.0, -0.060),
        "pelvis": (6 + lean_back, 4, pel_yaw),
        "spine_03": (6 + lean_back * 0.5, -5, sp_yaw),
        "head": (-4, 0, -pel_yaw * 0.5),
        "thigh_l": (-18 + 20 * (1 - abs(t - 0.35)), 8, 4),
        "calf_l": (28, 0, 0),
        "foot_l": (-10, 0, 0),
        "thigh_r": (tr_pitch, -6, 6),
        "calf_r": (cr_bend, 0, 0),
        "foot_r": (24 * max(0.0, 1.0 - max(0.0, t - 0.45) * 2.0), 0, 0),
        "upperarm_l": ar_l,
        "lowerarm_l": (-28, 0, 22),
        "upperarm_r": ar_r,
        "lowerarm_r": (-35, 0, -22),
    }
    pose_from_dict(arm, d)


def anim_volley(arm, t: float):
    """Mid-air athletic side-volley scissor strike."""
    whip = math.sin(math.pi * min(1.0, t * 1.25))
    d = {
        "pelvis_loc": (0.0, 0.0, 0.06 * whip),
        "pelvis": (-14 * whip, -22 * whip, 16 * whip),
        "spine_03": (-8 * whip, -10 * whip, -18 * whip),
        "head": (10 * whip, 8 * whip, 0),
        "thigh_l": (-20 - 15 * whip, 10, 0),
        "calf_l": (48 + 25 * whip, 0, 0),
        "thigh_r": (-68 * whip, -22 * whip, 18 * whip),
        "calf_r": (18 * (1 - whip) + 20, 0, 0),
        "foot_r": (26 * whip, 0, 0),
        "upperarm_l": (-22, -16 * whip + 18, 0),
        "lowerarm_l": (-32, 0, 20),
        "upperarm_r": (-18, 16 * whip - 18, 0),
        "lowerarm_r": (-32, 0, -20),
    }
    pose_from_dict(arm, d)


def anim_slide(arm, t: float):
    """Low football slide tackle over 0.60s (lean BACK on hip, extend right leg boot-up, tuck left leg)."""
    if t < 0.18:
        w = smoothstep(0.0, 0.18, t)
    elif t < 0.72:
        w = 1.0
    else:
        w = 1.0 - smoothstep(0.72, 1.0, t)

    d = {
        "pelvis_loc": (0.0, 0.06 * w, -0.045 - 0.64 * w),
        "pelvis": (-64 * w, -12 * w, -12 * w),
        "spine_03": (30 * w, 0, 10 * w),
        "neck_01": (16 * w, 0, 0),
        "head": (14 * w, 0, 0),
        # Right leg extended straight forward toward ball!
        "thigh_r": (-22 * w - 15, -6 * w, 0),
        "calf_r": (12 + 10 * (1 - w), 0, 0),
        "foot_r": (16 * w, 0, 0),
        # Left leg tucked cleanly under hip
        "thigh_l": (-15 - 12 * w, 16 * w, 12 * w),
        "calf_l": (28 + 72 * w, 0, 0),
        "foot_l": (-12, 0, 0),
        # Left arm bracing turf behind, right arm lifted for balance
        "upperarm_l": (36 * w - 8, 12 + 10 * w, 0),
        "lowerarm_l": (-24, 0, 18),
        "upperarm_r": (-44 * w - 8, -14 - 8 * w, 0),
        "lowerarm_r": (-32, 0, -18),
    }
    pose_from_dict(arm, d)


def anim_fall(arm, t: float):
    """Knock-down impact -> flat on turf -> push back up over 1.12s."""
    if t < 0.22:
        w = smoothstep(0.0, 0.22, t)
    elif t < 0.68:
        w = 1.0
    else:
        w = 1.0 - smoothstep(0.68, 1.0, t)
    push = smoothstep(0.65, 0.88, t) * (1.0 - smoothstep(0.88, 1.0, t))

    d = {
        "pelvis_loc": (0.0, 0.0, -0.045 - 0.68 * w + 0.14 * push),
        "pelvis": (-78 * w + 25 * push, -4 * w, 0),
        "spine_03": (14 * w - 12 * push, 0, 0),
        "head": (20 * w, 0, 0),
        "thigh_l": (-16 + 10 * w, 10 * w + 5, 0),
        "calf_l": (28 - 14 * w + 45 * push, 0, 0),
        "thigh_r": (-16 + 18 * w, -10 * w - 5, 0),
        "calf_r": (28 - 8 * w + 25 * push, 0, 0),
        "upperarm_l": (-48 * w, 16 + 8 * w, 0),
        "lowerarm_l": (-28, 0, 18),
        "upperarm_r": (-44 * w, -16 - 8 * w, 0),
        "lowerarm_r": (-28, 0, -18),
    }
    pose_from_dict(arm, d)


def anim_guard(arm, t: float):
    """Low wide goalkeeper / block ready stance."""
    s = math.sin(2.0 * math.pi * t)
    d = {
        "pelvis_loc": (0.0, 0.0, -0.14 + 0.01 * s),
        "pelvis": (14, 0, 0),
        "spine_02": (10, 0, 0),
        "spine_04": (8, 0, 0),
        "neck_01": (-14, 0, 0),
        "head": (-10, 0, 0),
        "thigh_l": (-34, 16, 6),
        "calf_l": (56, 0, 0),
        "foot_l": (-22, 0, 0),
        "thigh_r": (-34, -16, -6),
        "calf_r": (56, 0, 0),
        "foot_r": (-22, 0, 0),
        "upperarm_l": (-38, 12, 0),
        "lowerarm_l": (-64 + 4 * s, 0, 26),
        "upperarm_r": (-38, -12, 0),
        "lowerarm_r": (-64 + 4 * s, 0, -26),
    }
    pose_from_dict(arm, d)


def smoothstep(e0, e1, x):
    t = max(0.0, min(1.0, (x - e0) / max(1e-6, e1 - e0)))
    return t * t * (3.0 - 2.0 * t)


def render_pose_previews():
    """Render a quick visual contact sheet of key football poses on Davi's mesh for verification."""
    davi_fbx = PROJECT_ROOT / "Tools" / "EditorMigration" / "Sources" / "Meshes" / "Players" / "SKM_Fut_00_Davi.fbx"
    if not davi_fbx.exists():
        print("Skipping anim preview render (Davi FBX not generated yet)")
        return
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(davi_fbx), use_anim=False)
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_EEVEE"
    scene.render.resolution_x = 640
    scene.render.resolution_y = 640
    scene.world = bpy.data.worlds.new("W")
    scene.world.use_nodes = True
    bg = next(n for n in scene.world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs[0].default_value = (0.14, 0.19, 0.26, 1.0)
    bg.inputs[1].default_value = 0.9

    ld = bpy.data.lights.new("Key", "AREA")
    ld.energy, ld.size = 240, 2.0
    lo = bpy.data.objects.new("Key", ld)
    lo.location = (1.8, -2.5, 2.5)
    lo.rotation_euler = (math.radians(55), 0, math.radians(35))
    scene.collection.objects.link(lo)

    cam_data = bpy.data.cameras.new("Cam")
    cam = bpy.data.objects.new("Cam", cam_data)
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.location = Vector((1.75, -2.25, 1.15))
    cam_data.lens = 42
    cam.rotation_euler = (Vector((0, 0, 0.85)) - cam.location).to_track_quat("-Z", "Y").to_euler()

    for label, fn, t in (
        ("pose_idle.png", anim_idle, 0.0),
        ("pose_sprint.png", anim_sprint_fwd, 0.25),
        ("pose_kick_charge.png", anim_kick_charge, 0.0),
        ("pose_kick_strike.png", anim_kick_strike, 0.28),
        ("pose_slide.png", anim_slide, 0.45),
        ("pose_volley.png", anim_volley, 0.45),
    ):
        fn(arm, t)
        bpy.context.view_layer.update()
        scene.render.filepath = str(PREVIEW_DIR / label)
        bpy.ops.render.render(write_still=True)


def main():
    global PELVIS_UNIT_SCALE
    PELVIS_UNIT_SCALE = 100.0
    arm, _ = load_armature(with_mesh=False, cm_scale=True)
    clips = [
        ("AS_Fut_Idle", 60, 30, anim_idle, True),
        ("AS_Fut_Walk_Fwd", 30, 30, anim_walk_fwd, True),
        ("AS_Fut_Jog_Fwd", 21, 30, anim_jog_fwd, True),
        ("AS_Fut_Jog_Bwd", 21, 30, anim_jog_bwd, True),
        ("AS_Fut_Jog_Left", 20, 30, anim_jog_left, True),
        ("AS_Fut_Jog_Right", 20, 30, anim_jog_right, True),
        ("AS_Fut_Sprint_Fwd", 15, 30, anim_sprint_fwd, True),
        ("AS_Fut_Dribble_Fwd", 18, 30, anim_dribble_fwd, True),
        ("AS_Fut_Jump", 20, 30, anim_jump, False),
        ("AS_Fut_Kick_Charge", 15, 30, anim_kick_charge, True),
        ("AS_Fut_Kick_Strike", 14, 30, anim_kick_strike, False),
        ("AS_Fut_Volley", 15, 30, anim_volley, False),
        ("AS_Fut_Slide", 18, 30, anim_slide, False),
        ("AS_Fut_Fall", 34, 30, anim_fall, False),
        ("AS_Fut_Guard", 30, 30, anim_guard, True),
    ]
    for name, n_frames, fps, fn, loop in clips:
        build_clip(arm, name, n_frames, fps, fn, loop)
    PELVIS_UNIT_SCALE = 1.0
    render_pose_previews()
    print("generate_animations.py DONE")


if __name__ == "__main__":
    main()
