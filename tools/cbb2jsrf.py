#!/usr/bin/env python3
"""Converts a Bomb Rush Cyberfunk CrewBoom (.cbb or .zip containing .cbb) character mod
into a Jet2 custom character folder (custom/characters/<name>/).

Usage:
    uv run --python 3.12 --with UnityPy --with pillow tools/cbb2jsrf.py \
        ~/Downloads/togaupdate_crewboom.zip \
        ~/Games/Jet2/custom/characters/himiko-toga \
        --base-dat ~/Games/Jet2/game/Media/Player/Gum.dat \
        --name "Himiko Toga" --base-char Gum
"""
import argparse
import array
import hashlib
import io
import math
import os
import struct
import sys
import wave
import zipfile
from pathlib import Path

import UnityPy
from UnityPy.helpers.MeshHelper import MeshHandler
from PIL import Image


# Maps BRC / CrewBoom / common Unity Humanoid bone names (lowercased) to JSRF bone index 0..19.
# JSRF 20-bone skeleton (verified against Gum.dat):
#   0: root, 1: hips
#   2: leg1r (-X), 3: leg2r, 4: footr
#   5: leg1l (+X), 6: leg2l, 7: footl
#   8: s1 (spine), 9: s2 (chest), 10: neck, 11: head
#   12: shldr (-X), 13: arm1r, 14: arm2r, 15: handr
#   16: shldl (+X), 17: arm1l, 18: arm2l, 19: handl
BONE_NAME_MAP = {
    'root': 0, 'armature': 0,
    'hips': 1, 'pelvis': 1, 'hip': 1, 'root hips': 1, 'root pelvis': 1, 'root_hips': 1, 'root_pelvis': 1, '下半身': 1,
    'leg1r': 2, 'rightupleg': 2, 'r_thigh': 2, 'thigh_r': 2, 'upperleg_r': 2,
    'leg2r': 3, 'rightleg': 3, 'r_calf': 3, 'calf_r': 3, 'lowerleg_r': 3, 'shin_r': 3,
    'footr': 4, 'toesr': 4, 'rightfoot': 4, 'righttoebase': 4, 'r_foot': 4, 'foot_r': 4,
    'leg1l': 5, 'leftupleg': 5, 'l_thigh': 5, 'thigh_l': 5, 'upperleg_l': 5,
    'leg2l': 6, 'leftleg': 6, 'l_calf': 6, 'calf_l': 6, 'lowerleg_l': 6, 'shin_l': 6,
    'footl': 7, 'toesl': 7, 'leftfoot': 7, 'lefttoebase': 7, 'l_foot': 7, 'foot_l': 7,
    's1': 8, 'spine': 8, 'spine1': 8, 'waist': 8, 'spine lower': 8, 'spine_lower': 8, '上半身': 8,
    's2': 9, 'chest': 9, 'upperchest': 9, 'spine2': 9, 'torso': 9, 'spine upper': 9, 'spine_upper': 9, 'upper spine': 9, '上半身2': 9,
    'neck': 10, '首': 10,
    'head': 11, '頭': 11,
    'shldr': 12, 'shoulderr': 12, 'rightshoulder': 12, 'r_clavicle': 12, 'clavicle_r': 12,
    'arm1r': 13, 'rightarm': 13, 'r_upperarm': 13, 'upperarm_r': 13,
    'arm2r': 14, 'rightforearm': 14, 'r_forearm': 14, 'forearm_r': 14, 'lowerarm_r': 14,
    'handr': 15, 'righthand': 15, 'r_hand': 15, 'hand_r': 15,
    'shldl': 16, 'shoulderl': 16, 'leftshoulder': 16, 'l_clavicle': 16, 'clavicle_l': 16,
    'arm1l': 17, 'leftarm': 17, 'l_upperarm': 17, 'upperarm_l': 17,
    'arm2l': 18, 'leftforearm': 18, 'l_forearm': 18, 'forearm_l': 18, 'lowerarm_l': 18,
    'handl': 19, 'lefthand': 19, 'l_hand': 19, 'hand_l': 19,
}


def quat_to_mat4(q, t, s):
    x, y, z, w = q.x, q.y, q.z, q.w
    xx, yy, zz = x * x, y * y, z * z
    xy, xz, yz = x * y, x * z, y * z
    wx, wy, wz = w * x, w * y, w * z
    sx, sy, sz = s.x, s.y, s.z
    return [
        [(1 - 2 * (yy + zz)) * sx, (2 * (xy - wz)) * sy,      (2 * (xz + wy)) * sz,      t.x],
        [(2 * (xy + wz)) * sx,      (1 - 2 * (xx + zz)) * sy, (2 * (yz - wx)) * sz,      t.y],
        [(2 * (xz - wy)) * sx,      (2 * (yz + wx)) * sy,      (1 - 2 * (xx + yy)) * sz, t.z],
        [0.0, 0.0, 0.0, 1.0],
    ]


def mat4_mul(a, b):
    out = [[0.0] * 4 for _ in range(4)]
    for i in range(4):
        for j in range(4):
            out[i][j] = sum(a[i][k] * b[k][j] for k in range(4))
    return out


def mat4_vec(m, v, w=1.0):
    return (
        m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2] + m[0][3] * w,
        m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2] + m[1][3] * w,
        m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2] + m[2][3] * w,
    )


def unity_mat4_to_list(m):
    return [
        [m.e00, m.e01, m.e02, m.e03],
        [m.e10, m.e11, m.e12, m.e13],
        [m.e20, m.e21, m.e22, m.e23],
        [m.e30, m.e31, m.e32, m.e33],
    ]


def normalize3(v):
    l = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    if l < 1e-30:
        return (0.0, 1.0, 0.0)
    return (v[0] / l, v[1] / l, v[2] / l)


# Canonical Unity Humanoid bone index (m_Human.m_HumanBoneIndex) -> JSRF bone index 0..19.
UNITY_HUMAN_TO_JSRF = {
    0: 1,   # Hips
    1: 5,   # LeftUpperLeg
    2: 2,   # RightUpperLeg
    3: 6,   # LeftLowerLeg
    4: 3,   # RightLowerLeg
    5: 7,   # LeftFoot
    6: 4,   # RightFoot
    7: 8,   # Spine
    8: 9,   # Chest
    9: 9,   # UpperChest
    10: 10, # Neck
    11: 11, # Head
    12: 16, # LeftShoulder
    13: 12, # RightShoulder
    14: 17, # LeftUpperArm
    15: 13, # RightUpperArm
    16: 18, # LeftLowerArm
    17: 14, # RightLowerArm
    18: 19, # LeftHand
    19: 15, # RightHand
    20: 7,  # LeftToes
    21: 4,  # RightToes
}

# Unity Humanoid finger bone indices (24..53): (side, kind, segment_0_to_2)
UNITY_HUMAN_FINGER_MAP = {
    24: ('l', 'thumb', 0),  25: ('l', 'thumb', 1),  26: ('l', 'thumb', 2),
    27: ('l', 'finger', 0), 28: ('l', 'finger', 1), 29: ('l', 'finger', 2),
    30: ('l', 'finger', 0), 31: ('l', 'finger', 1), 32: ('l', 'finger', 2),
    33: ('l', 'finger', 0), 34: ('l', 'finger', 1), 35: ('l', 'finger', 2),
    36: ('l', 'finger', 0), 37: ('l', 'finger', 1), 38: ('l', 'finger', 2),
    39: ('r', 'thumb', 0),  40: ('r', 'thumb', 1),  41: ('r', 'thumb', 2),
    42: ('r', 'finger', 0), 43: ('r', 'finger', 1), 44: ('r', 'finger', 2),
    45: ('r', 'finger', 0), 46: ('r', 'finger', 1), 47: ('r', 'finger', 2),
    48: ('r', 'finger', 0), 49: ('r', 'finger', 1), 50: ('r', 'finger', 2),
    51: ('r', 'finger', 0), 52: ('r', 'finger', 1), 53: ('r', 'finger', 2),
}


def extract_avatar_bone_map(env) -> tuple[dict[str, int], dict[str, tuple[str, str, int]]]:
    """Reads Unity's Avatar.m_Human.m_HumanBoneIndex -> h.m_Skeleton.m_ID to get the exact
    authoritative Transform name -> JSRF bone mapping and finger-bone metadata."""
    name_to_jsrf: dict[str, int] = {}
    name_to_finger: dict[str, tuple[str, str, int]] = {}
    for obj in env.objects:
        if obj.type.name != 'Avatar':
            continue
        try:
            av = obj.read()
            tos = dict(av.m_TOS)
            h = av.m_Avatar.m_Human.data
            hskel = h.m_Skeleton.data
            for hid, jb in UNITY_HUMAN_TO_JSRF.items():
                if hid >= len(h.m_HumanBoneIndex):
                    continue
                sidx = h.m_HumanBoneIndex[hid]
                if 0 <= sidx < len(hskel.m_ID):
                    full_path = tos.get(hskel.m_ID[sidx], '')
                    if full_path:
                        leaf = full_path.split('/')[-1].lower().strip()
                        if leaf in ('root', 'armature') and jb == 1:
                            continue
                        if leaf:
                            name_to_jsrf[leaf] = jb
                        name_to_jsrf[full_path.lower().strip()] = jb
            for hid, finfo in UNITY_HUMAN_FINGER_MAP.items():
                if hid >= len(h.m_HumanBoneIndex):
                    continue
                sidx = h.m_HumanBoneIndex[hid]
                if 0 <= sidx < len(hskel.m_ID):
                    full_path = tos.get(hskel.m_ID[sidx], '')
                    if full_path:
                        leaf = full_path.split('/')[-1].lower().strip()
                        if leaf:
                            name_to_finger[leaf] = finfo
        except Exception:
            continue
        if name_to_jsrf:
            break
    return name_to_jsrf, name_to_finger


def build_transform_cache(env):
    transforms = {}
    for obj in env.objects:
        if obj.type.name == 'Transform':
            tr = obj.read()
            transforms[obj.path_id] = tr

    avatar_map, finger_map = extract_avatar_bone_map(env)
    world_cache = {}

    def get_world(pid):
        if pid in world_cache:
            return world_cache[pid]
        tr = transforms.get(pid)
        if tr is None:
            ident = [[1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]
            return ident
        local = quat_to_mat4(tr.m_LocalRotation, tr.m_LocalPosition, tr.m_LocalScale)
        father = tr.m_Father.path_id if tr.m_Father else 0
        if father and father in transforms:
            m = mat4_mul(get_world(father), local)
        else:
            m = local
        world_cache[pid] = m
        return m

    def get_go_name(pid):
        tr = transforms.get(pid)
        if tr and tr.m_GameObject and tr.m_GameObject.path_id:
            return tr.m_GameObject.read().m_Name
        return ''

    def lookup_exact_bone(pid):
        raw = get_go_name(pid).lower().strip()
        if raw in avatar_map:
            return avatar_map[raw]
        clean = raw.replace('mixamorig:', '').strip()
        if clean in BONE_NAME_MAP:
            return BONE_NAME_MAP[clean]
        # Handle Blender .L/.R suffix on already-sided BRC names (e.g. leg1l.L, arm1r.R)
        for suf in ('.l', '.r', '_l', '_r'):
            if clean.endswith(suf) and clean[:-len(suf)] in BONE_NAME_MAP:
                return BONE_NAME_MAP[clean[:-len(suf)]]
        return None

    def map_bone_to_jsrf(pid):
        cur = pid
        visited = set()
        while cur and cur in transforms and cur not in visited:
            visited.add(cur)
            jb = lookup_exact_bone(cur)
            if jb is not None:
                # Never skin mesh vertices to root (bone 0): during air tricks/flips
                # bone 0 stays upright while hips (bone 1) flips, detaching props!
                return 1 if jb == 0 else jb
            father = transforms[cur].m_Father.path_id if transforms[cur].m_Father else 0
            cur = father
        return 1  # fallback to hips

    def lookup_finger(pid):
        """Returns (side 'l'|'r', kind 'thumb'|'finger', seg 0..2) if pid is a finger bone, else None."""
        jb_hand = map_bone_to_jsrf(pid)
        if jb_hand not in (15, 19) or lookup_exact_bone(pid) is not None:
            return None
        side = 'r' if jb_hand == 15 else 'l'
        raw = get_go_name(pid).lower().strip()
        if raw in finger_map:
            return finger_map[raw]
        # Name fallback for rigs without Unity Humanoid finger slots (e.g. BRC f1l..f12l, MMD/Rigify)
        is_thumb = 'thumb' in raw or '親指' in raw
        is_f = is_thumb or any(k in raw for k in ('index', 'middle', 'ring', 'pinky', 'little', 'finger', '人指', '中指', '薬指', '小指'))
        if not is_f and len(raw) >= 3 and raw[0] == 'f' and raw[1].isdigit() and raw[-1] in ('l', 'r'):
            is_f = True
        if not is_f or 'palm' in raw or 'metacarp' in raw:
            return None
        # Count finger ancestors to determine segment 0 (proximal), 1 (intermediate), 2 (distal)
        seg = 0
        cur = transforms[pid].m_Father.path_id if pid in transforms and transforms[pid].m_Father else 0
        seen = {pid}
        while cur and cur in transforms and cur not in seen:
            seen.add(cur)
            if lookup_exact_bone(cur) is not None:
                break
            cnm = get_go_name(cur).lower().strip()
            if 'palm' in cnm or 'metacarp' in cnm:
                break
            if any(k in cnm for k in ('thumb', 'index', 'middle', 'ring', 'pinky', 'little', 'finger', '親指', '人指', '中指', '薬指', '小指')) or (
                len(cnm) >= 3 and cnm[0] == 'f' and cnm[1].isdigit() and cnm[-1] in ('l', 'r')
            ):
                seg += 1
            cur = transforms[cur].m_Father.path_id if transforms[cur].m_Father else 0
        return (side, 'thumb' if is_thumb else 'finger', min(seg, 2))

    return transforms, get_world, get_go_name, map_bone_to_jsrf, lookup_exact_bone, lookup_finger


def load_cbb_bytes(path: Path):
    if path.suffix.lower() == '.zip':
        with zipfile.ZipFile(path) as z:
            for name in z.namelist():
                if name.lower().endswith('.cbb'):
                    return z.read(name), Path(name).stem
        sys.exit(f'No .cbb file found inside {path}')
    return path.read_bytes(), path.stem


# Primary child of each JSRF limb bone used to rotate A/T-pose limbs into JSRF's bind pose.
# Torso (1, 8, 9, 10, 11) and clavicles (12, 16) stay unrotated so collars, chests, and necks never shear.
JSRF_BONE_CHILD = {
    2: 3,   # leg1r -> leg2r
    3: 4,   # leg2r -> footr
    5: 6,   # leg1l -> leg2l
    6: 7,   # leg2l -> footl
    13: 14, # arm1r -> arm2r
    14: 15, # arm2r -> handr
    17: 18, # arm1l -> arm2l
    18: 19, # arm2l -> handl
}

JSRF_BONE_PARENT = {
    4: 3, 7: 6, 11: 10, 15: 14, 19: 18,
}

# Parent-before-child traversal for continuous forward-kinematics (FK) retargeting.
JSRF_TREE_ORDER = (
    (1, 0),
    (8, 1), (9, 8), (10, 9), (11, 10),
    (12, 9), (13, 12), (14, 13), (15, 14),
    (16, 9), (17, 16), (18, 17), (19, 18),
    (2, 1), (3, 2), (4, 3),
    (5, 1), (6, 5), (7, 6),
)


def rot_between(u, v):
    """3x3 rotation matrix rotating unit vector u onto unit vector v."""
    ux, uy, uz = normalize3(u)
    vx, vy, vz = normalize3(v)
    dot = max(-1.0, min(1.0, ux * vx + uy * vy + uz * vz))
    if dot > 0.99999:
        return ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
    cx = uy * vz - uz * vy
    cy = uz * vx - ux * vz
    cz = ux * vy - uy * vx
    s = math.sqrt(cx * cx + cy * cy + cz * cz)
    if s < 1e-6:
        return ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
    kx, ky, kz = cx / s, cy / s, cz / s
    c = dot
    t = 1.0 - c
    return (
        (t * kx * kx + c,      t * kx * ky - s * kz, t * kx * kz + s * ky),
        (t * kx * ky + s * kz, t * ky * ky + c,      t * ky * kz - s * kx),
        (t * kx * kz - s * ky, t * ky * kz + s * kx, t * kz * kz + c),
    )


def mat3_mul(a, b):
    return tuple(
        tuple(a[i][0]*b[0][j] + a[i][1]*b[1][j] + a[i][2]*b[2][j] for j in range(3))
        for i in range(3)
    )


def mat3_vec(m, v):
    return (
        m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2],
        m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
        m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2],
    )


def read_jsrf_bone_positions(base_dat: bytes):
    """Reads the 20 world-space bind-pose bone positions from base_dat section 1 entry 0."""
    sections = unpack_file_section(base_dat)
    sec1 = unpack_file_section(sections[1])
    m = sec1[0]
    pos = {}
    for p in range(20):
        po = 16 + p * 128
        pos[p] = struct.unpack_from('<3f', m, po + 0x20)
    return pos


def resolve_material_texture(mat_pptr, tex_by_id):
    """Returns (tex_path_id, mat_name) for a Unity Material PPtr or ObjectReader, or (None, mat_name)."""
    if mat_pptr is None or not getattr(mat_pptr, 'path_id', 0):
        return None, ''
    if getattr(mat_pptr, 'file_id', 0) not in (0, None):
        return None, ''
    try:
        mat = mat_pptr.read()
    except Exception:
        return None, ''
    mat_name = getattr(mat, 'm_Name', '')
    props = getattr(mat, 'm_SavedProperties', None)
    if not props:
        return None, mat_name
    tex_envs = getattr(props, 'm_TexEnvs', [])
    fallback = None
    for k, te in tex_envs:
        tp = getattr(te, 'm_Texture', None)
        if tp and tp.path_id in tex_by_id:
            kl = k.lower()
            if 'main' in kl or 'base' in kl or 'albedo' in kl or 'diff' in kl:
                return tp.path_id, mat_name
            if fallback is None and 'normal' not in kl and 'bump' not in kl and 'spec' not in kl and 'emiss' not in kl:
                fallback = tp.path_id
    return fallback, mat_name


UNTEX_OVERLAY_SUBSTR = (
    'eye_star', 'eye_heart', 'cheek', 'suzi', 'blush', 'sweat', 'tear', 'expression', 'hyoujou',
)


def is_hidden_material(mat_pptr, mat_name: str, tid) -> bool:
    ml = mat_name.lower().strip()
    if 'outline' in ml or ml in ('inv', 'invisible'):
        return True
    # Only honor untextured expression decals or alpha==0 hiding when no texture is bound
    # (CrewBoom's character shader often leaves an unused _Color at (0,0,0,0) on textured materials).
    if tid is not None:
        return False
    if any(k in ml for k in UNTEX_OVERLAY_SUBSTR):
        return True
    if mat_pptr is None or not getattr(mat_pptr, 'path_id', 0) or getattr(mat_pptr, 'file_id', 0) not in (0, None):
        return False
    try:
        mat = mat_pptr.read()
        props = getattr(mat, 'm_SavedProperties', None)
        if props:
            for k, v in getattr(props, 'm_Colors', []):
                kl = k.lower()
                if kl in ('_color', '_basecolor', '_maincolor') and getattr(v, 'a', 1.0) < 0.05:
                    return True
    except Exception:
        pass
    return False


# ---- Secondary spring-bone detection & packing ---------------------------------------------

CUSTOM_SPRING_MAGIC = 0x47525053
CUSTOM_SPRING_MAX_GROUPS = 10
CUSTOM_SPRING_MAX_BONES = 19

SPRING_HARD_EXCLUDE_SUBSTR = (
    'thumb', 'index', 'middle', 'ring', 'pinky', 'palm', 'finger', 'toe',
    'eye', 'brow', 'lid', 'jaw', 'mouth', 'lip', 'tongue', 'cheek', 'nose',
    'ik', 'twist', 'bend', 'forearm', 'helper', 'weapon', 'muzzle', 'jetpack', 'boost', 'attach',
    'ctrl', 'control', 'target', 'pole', 'root', 'unused', 'camera',
    'breast', 'boob', 'bust', 'butt',
)

SPRING_BODY_EXCLUDE_SUBSTR = (
    'spine', 'chest', 'torso', 'pelvis', 'hip',
    'shoulder', 'clavicle', 'collar', 'arm', 'elbow', 'wrist', 'hand',
    'leg', 'thigh', 'knee', 'calf', 'shin', 'foot', 'ankle', 'neck', 'head',
)

SPRING_INCLUDE_SUBSTR = (
    'scarf', 'hair', 'tail', 'ribbon', 'tie', 'cape', 'coat', 'skirt',
    'twin', 'bang', 'ponytail', 'ptail', 'bun', 'wing', 'strap', 'bag',
    'ear', 'jacketback', 'sleeve', 'braid', 'ahoge', 'cloak', 'muffler',
    'cloth', 'tassel', 'sash', 'apron', 'frill', 'chain', 'hood',
    # Japanese MMD cloth/hair bone names (e.g. スカートＡ１, 髪, リボン, ネクタイ, 袖)
    'スカート', '髪', 'もみあげ', 'ツイン', 'ポニ', 'リボン', 'ネクタイ',
    'マフラー', 'マント', 'コート', '袖', '尻尾', 'しっぽ', '裾', '帯', '紐', 'フリル', 'エプロン',
)


def is_excluded_spring_name(name_low: str) -> bool:
    if any(k in name_low for k in SPRING_HARD_EXCLUDE_SUBSTR):
        return True
    # BRC finger naming: f1l..f12l, f1r..f12r
    if len(name_low) >= 3 and name_low[0] == 'f' and name_low[1].isdigit() and name_low[-1] in ('l', 'r'):
        return True
    # Allow accessory bones named after their parent limb (e.g. thighstrap, shinstrap, armribbon)
    if any(k in name_low for k in SPRING_INCLUDE_SUBSTR):
        return False
    if any(k in name_low for k in SPRING_BODY_EXCLUDE_SUBSTR):
        return True
    return False


def spring_physics_params(name_low: str) -> tuple[float, float, float]:
    """Returns (gravity, damping, stiffness) tuned by accessory kind."""
    if any(k in name_low for k in ('skirt', 'スカート', '裾')):
        return (-0.20, 0.60, 0.085)
    if any(k in name_low for k in ('scarf', 'ribbon', 'cape', 'muffler', 'tie', 'strap', 'sash', 'cloak', 'リボン', 'ネクタイ', 'マフラー', 'マント', '帯', '紐')):
        return (-0.38, 0.78, 0.015)
    if any(k in name_low for k in ('tail', 'coat', 'jacket', 'apron', 'bag', 'コート', '尻尾', 'しっぽ', 'エプロン')):
        return (-0.24, 0.74, 0.045)
    return (-0.14, 0.56, 0.045)


def list_cbb_outfits(cbb_bytes: bytes, env=None) -> list[tuple[int, str]]:
    """Returns [(outfit_idx, outfit_name), ...] from CrewBoom CharacterDefinition.Outfits."""
    if env is None:
        env = UnityPy.load(cbb_bytes)
    by_id = {o.path_id: o for o in env.objects}
    for obj in env.objects:
        if obj.type.name != 'MonoBehaviour':
            continue
        try:
            tree = obj.read_typetree()
        except Exception:
            continue
        if 'Outfits' not in tree or 'Renderers' not in tree:
            continue
        out = []
        for i, op in enumerate(tree.get('Outfits') or []):
            pid = op.get('m_PathID', 0) if isinstance(op, dict) else 0
            oname = f'Outfit {i + 1}'
            if pid in by_id:
                try:
                    ot = by_id[pid].read_typetree()
                    if ot.get('Name'):
                        oname = str(ot['Name']).strip()
                except Exception:
                    pass
            out.append((i, oname))
        if out:
            return out
    return [(0, 'Default')]


def select_outfit_smrs(env, transforms, get_go_name, outfit_idx: int = 0):
    """Selects [(smr, override_mat_path_ids_or_None), ...] for the requested CrewBoom outfit (default 0)
    using CharacterDefinition.Renderers + Outfits[outfit_idx].EnabledRenderers + MaterialContainers,
    plus any always-on active SkinnedMeshRenderers on the same character prefab (e.g. Face, Eyes)."""
    def get_root_transform(pid):
        cur = pid
        visited = set()
        while cur and cur in transforms and cur not in visited:
            visited.add(cur)
            father = transforms[cur].m_Father.path_id if transforms[cur].m_Father else 0
            if not father or father not in transforms:
                return cur
            cur = father
        return cur

    def smr_root_and_active(smr):
        go = smr.m_GameObject.read() if smr.m_GameObject and smr.m_GameObject.path_id else None
        if go is None:
            return 0, True
        tr_pid = 0
        for comp in getattr(go, 'm_Component', []):
            cp = comp.component
            if cp and cp.path_id in transforms:
                tr_pid = cp.path_id
                break
        if not tr_pid:
            return 0, bool(getattr(go, 'm_IsActive', True))
        cur = tr_pid
        visited = set()
        active = True
        root = tr_pid
        while cur and cur in transforms and cur not in visited:
            visited.add(cur)
            t = transforms[cur]
            g = t.m_GameObject.read() if t.m_GameObject and t.m_GameObject.path_id else None
            if g is not None and not getattr(g, 'm_IsActive', True):
                active = False
            father = t.m_Father.path_id if t.m_Father else 0
            if not father or father not in transforms:
                root = cur
                break
            cur = father
        return root, active

    by_id = {o.path_id: o for o in env.objects}
    for obj in env.objects:
        if obj.type.name != 'MonoBehaviour':
            continue
        try:
            tree = obj.read_typetree()
        except Exception:
            continue
        if 'Renderers' not in tree or 'Outfits' not in tree:
            continue
        renderers = tree.get('Renderers') or []
        outfits = tree.get('Outfits') or []
        enabled = None
        mat_containers = None
        if outfits:
            oi = max(0, min(outfit_idx, len(outfits) - 1))
            op = outfits[oi].get('m_PathID', 0) if isinstance(outfits[oi], dict) else 0
            if op in by_id:
                try:
                    ot = by_id[op].read_typetree()
                    enabled = ot.get('EnabledRenderers')
                    mat_containers = ot.get('MaterialContainers')
                except Exception:
                    pass
        smrs = []
        seen_mesh = set()
        for idx, rp in enumerate(renderers):
            if enabled is not None and idx < len(enabled) and not enabled[idx]:
                continue
            rpid = rp.get('m_PathID', 0) if isinstance(rp, dict) else 0
            if rpid not in by_id or by_id[rpid].type.name != 'SkinnedMeshRenderer':
                continue
            smr = by_id[rpid].read()
            if not smr.m_Mesh or not smr.m_Mesh.path_id or getattr(smr.m_Mesh, 'file_id', 0) != 0:
                continue
            go = smr.m_GameObject.read() if smr.m_GameObject and smr.m_GameObject.path_id else None
            if go and 'outline' in go.m_Name.lower():
                continue
            if smr.m_Mesh.path_id in seen_mesh:
                continue
            seen_mesh.add(smr.m_Mesh.path_id)
            override_mats = None
            if mat_containers and idx < len(mat_containers):
                mcp = mat_containers[idx].get('m_PathID', 0) if isinstance(mat_containers[idx], dict) else 0
                if mcp in by_id:
                    try:
                        mc = by_id[mcp].read_typetree()
                        override_mats = [m.get('m_PathID', 0) for m in (mc.get('Materials') or []) if isinstance(m, dict)]
                    except Exception:
                        pass
            smrs.append((smr, override_mats))
        if smrs:
            # Also include any always-on active & enabled SMRs on the same root prefab that were
            # not listed in CharacterDefinition.Renderers (e.g. Killua/Kurapika/Leorio's Face,
            # Stocking's eyes), without re-enabling renderers toggled off by EnabledRenderers.
            cd_rpids = {rp.get('m_PathID', 0) for rp in renderers if isinstance(rp, dict)}
            prefab_roots = set()
            for smr_i, _ in smrs:
                rp_i, _ = smr_root_and_active(smr_i)
                if rp_i:
                    prefab_roots.add(rp_i)
            for extra_obj in env.objects:
                if extra_obj.type.name != 'SkinnedMeshRenderer' or extra_obj.path_id in cd_rpids:
                    continue
                esmr = extra_obj.read()
                if not getattr(esmr, 'm_Enabled', True):
                    continue
                if not esmr.m_Mesh or not esmr.m_Mesh.path_id or getattr(esmr.m_Mesh, 'file_id', 0) != 0:
                    continue
                if esmr.m_Mesh.path_id in seen_mesh:
                    continue
                ego = esmr.m_GameObject.read() if esmr.m_GameObject and esmr.m_GameObject.path_id else None
                if ego and 'outline' in ego.m_Name.lower():
                    continue
                eroot, eactive = smr_root_and_active(esmr)
                if eactive and eroot and eroot in prefab_roots:
                    seen_mesh.add(esmr.m_Mesh.path_id)
                    smrs.append((esmr, None))
            return smrs

    # Fallback: active SMRs on the first root prefab

    smrs = []
    seen_mesh_ids = set()
    chosen_root = None
    for obj in env.objects:
        if obj.type.name == 'SkinnedMeshRenderer':
            smr = obj.read()
            if not smr.m_Mesh or not smr.m_Mesh.path_id or getattr(smr.m_Mesh, 'file_id', 0) != 0:
                continue
            go = smr.m_GameObject.read() if smr.m_GameObject and smr.m_GameObject.path_id else None
            if go is not None and not getattr(go, 'm_IsActive', True):
                continue
            if go and 'outline' in go.m_Name.lower():
                continue
            tr_pid = 0
            if go is not None:
                for comp in getattr(go, 'm_Component', []):
                    cp = comp.component
                    if cp and cp.path_id in transforms:
                        tr_pid = cp.path_id
                        break
            root_pid = get_root_transform(tr_pid) if tr_pid else 0
            if chosen_root is None and root_pid:
                chosen_root = root_pid
            elif chosen_root and root_pid and root_pid != chosen_root:
                continue
            if smr.m_Mesh.path_id in seen_mesh_ids:
                continue
            seen_mesh_ids.add(smr.m_Mesh.path_id)
            smrs.append((smr, None))
    return smrs


def detect_spring_groups(smrs, transforms, get_go_name, map_bone_to_jsrf, lookup_exact_bone):
    """Finds secondary spring-bone chains (scarves, hair, tails, ribbons, etc.) among non-core bones
    and packs them into up to 10 groups of <=19 bones each, ordered parent-before-child.
    Returns (groups, pid_to_spring) where pid_to_spring[pid] = (group_idx, local_bone_idx)."""
    all_bone_pids = set()
    for smr in smrs:
        for b in smr.m_Bones:
            if b.path_id in transforms:
                all_bone_pids.add(b.path_id)

    # Candidate non-core bones: keep only bones whose own name or a non-core ancestor matches
    # SPRING_INCLUDE_SUBSTR (so unrelated torso/root parents like MMD センター/上半身 are never pulled in).
    raw_cands = set()
    for pid in all_bone_pids:
        if lookup_exact_bone(pid) is not None:
            continue
        nm = get_go_name(pid).lower().strip()
        if is_excluded_spring_name(nm):
            continue
        raw_cands.add(pid)

    def has_spring_kw_in_lineage(pid: int) -> bool:
        cur = pid
        seen = set()
        while cur in raw_cands and cur not in seen:
            seen.add(cur)
            nm = get_go_name(cur).lower()
            if any(k in nm for k in SPRING_INCLUDE_SUBSTR):
                return True
            cur = transforms[cur].m_Father.path_id if transforms[cur].m_Father else 0
        return False

    cands = {pid for pid in raw_cands if has_spring_kw_in_lineage(pid)}

    # Build parent->children among candidates
    children = {pid: [] for pid in cands}
    roots = []
    for pid in sorted(cands):
        fpid = transforms[pid].m_Father.path_id if transforms[pid].m_Father else 0
        if fpid in cands:
            children[fpid].append(pid)
        else:
            roots.append(pid)

    # Extract trees rooted at `roots`. When a container root (like MMD スカート親) has multiple
    # child branches totaling > CUSTOM_SPRING_MAX_BONES, split it into its individual child chains
    # so all skirt panels around the waist are preserved instead of truncating at 19 bones.
    def collect_subtree(start_pid: int) -> list[int]:
        order = []
        q = [start_pid]
        while q:
            cur = q.pop(0)
            order.append(cur)
            for ch in sorted(children[cur], key=lambda p: get_go_name(p)):
                q.append(ch)
        return order

    work_roots = sorted(roots, key=lambda p: get_go_name(p))
    trees = []
    while work_roots:
        r = work_roots.pop(0)
        order = collect_subtree(r)
        if len(order) > CUSTOM_SPRING_MAX_BONES and len(children[r]) > 1:
            for ch in sorted(children[r], key=lambda p: get_go_name(p)):
                work_roots.append(ch)
            continue
        parent_body = map_bone_to_jsrf(r)
        # Attach spring chains to torso, head, legs (thigh/shin straps), or arms (sleeves/ribbons),
        # excluding feet (skates/wings) and hands (held props).
        if parent_body not in (1, 2, 3, 5, 6, 8, 9, 10, 11, 13, 14, 17, 18):
            continue
        # Iteratively trim unweighted MMD/VRoid/DIVA tip chains (先 / _end / _end_end... / _nub)
        # from leaf nodes so multi-panel skirts (e.g. Ribbon Girl Miku's 11 chains with 4x _end
        # dummy tails) fit completely within 10 groups without dropping half the skirt.
        if len(order) >= 3:
            kept_set = set(order)
            while len(kept_set) >= 3:
                rem = []
                for p in list(kept_set):
                    has_kept_child = any(ch in kept_set for ch in children[p])
                    nm_p = get_go_name(p)
                    if not has_kept_child and (nm_p.endswith('先') or nm_p.lower().endswith(('_end', '_nub'))):
                        rem.append(p)
                if not rem:
                    break
                for p in rem:
                    if len(kept_set) > 2:
                        kept_set.remove(p)
            order = [p for p in order if p in kept_set]
        if len(order) >= 2:
            trees.append((parent_body, get_go_name(r), order[:CUSTOM_SPRING_MAX_BONES]))

    # Group chains by (parent_body, name) with skirt/lower-body chains kept in contiguous order
    # so adjacent skirt panels share the same spring group and minimize cross-group seams.
    trees.sort(key=lambda t: (0 if t[0] == 1 else 1, -len(t[2]) if t[0] != 1 else 0, t[1]))

    # Bin-pack trees into up to CUSTOM_SPRING_MAX_GROUPS groups of <= CUSTOM_SPRING_MAX_BONES
    groups = []  # list of list of (pid, local_parent_idx, parent_body_bone)
    pid_to_spring = {}
    for parent_body, _rname, order in trees:
        placed = False
        for g_idx, grp in enumerate(groups):
            if len(grp) + len(order) <= CUSTOM_SPRING_MAX_BONES:
                local_map = {}
                for p in order:
                    fpid = transforms[p].m_Father.path_id if transforms[p].m_Father else 0
                    lpar = local_map.get(fpid, -1)
                    lidx = len(grp)
                    grp.append((p, lpar, parent_body))
                    local_map[p] = lidx
                    pid_to_spring[p] = (g_idx, lidx)
                placed = True
                break
        if not placed and len(groups) < CUSTOM_SPRING_MAX_GROUPS:
            g_idx = len(groups)
            grp = []
            local_map = {}
            for p in order:
                fpid = transforms[p].m_Father.path_id if transforms[p].m_Father else 0
                lpar = local_map.get(fpid, -1)
                lidx = len(grp)
                grp.append((p, lpar, parent_body))
                local_map[p] = lidx
                pid_to_spring[p] = (g_idx, lidx)
            groups.append(grp)

    return groups, pid_to_spring


def load_cbb_context(cbb_bytes: bytes):
    """Loads a .cbb UnityFS bundle once and caches its transform hierarchy and Texture2Ds."""
    env = UnityPy.load(cbb_bytes)
    tr_cache = build_transform_cache(env)
    tex_by_id = {}
    tex_candidates = []
    graffiti_tex = None
    for obj in env.objects:
        if obj.type.name == 'Texture2D':
            t = obj.read()
            name = getattr(t, 'm_Name', '')
            if 'graffiti' in name.lower():
                graffiti_tex = t
            else:
                tex_by_id[obj.path_id] = t
                tex_candidates.append((t.m_Width * t.m_Height, obj.path_id, t))
    tex_candidates.sort(key=lambda x: x[0], reverse=True)
    default_tex_id = tex_candidates[0][1] if tex_candidates else None
    if default_tex_id is None and graffiti_tex is None:
        sys.exit('No Texture2D found in .cbb')
    return {
        'env': env,
        'tr_cache': tr_cache,
        'tex_by_id': tex_by_id,
        'default_tex_id': default_tex_id,
        'graffiti_tex': graffiti_tex,
        'swizzled_cache': {},
    }


def rot_axis_angle_4x4(axis, angle_rad: float, pivot):
    """4x4 world-space rotation matrix by angle_rad around unit `axis` passing through `pivot`."""
    ax, ay, az = normalize3(axis)
    c = math.cos(angle_rad)
    s = math.sin(angle_rad)
    t = 1.0 - c
    r00, r01, r02 = t*ax*ax + c,    t*ax*ay - s*az, t*ax*az + s*ay
    r10, r11, r12 = t*ax*ay + s*az, t*ay*ay + c,    t*ay*az - s*ax
    r20, r21, r22 = t*ax*az - s*ay, t*ay*az + s*ax, t*az*az + c
    px, py, pz = pivot
    tx = px - (r00*px + r01*py + r02*pz)
    ty = py - (r10*px + r11*py + r12*pz)
    tz = pz - (r20*px + r21*py + r22*pz)
    return [
        [r00, r01, r02, tx],
        [r10, r11, r12, ty],
        [r20, r21, r22, tz],
        [0.0, 0.0, 0.0, 1.0],
    ]


def compute_curled_finger_worlds(smrs, transforms, get_world, lookup_exact_bone, lookup_finger):
    """Computes world-space 4x4 bone matrices with fingers curled into a relaxed JSRF half-fist
    before collapsing onto the single hand bone (15/19), so BRC hands don't look like flat paddles."""
    all_pids = set()
    core_pos = {}
    for smr in smrs:
        for b in smr.m_Bones:
            pid = b.path_id
            if pid not in transforms:
                continue
            all_pids.add(pid)
            jb = lookup_exact_bone(pid)
            if jb in (1, 11, 14, 15, 18, 19) and jb not in core_pos:
                wm = get_world(pid)
                core_pos[jb] = (wm[0][3], wm[1][3], wm[2][3])

    def vsub(a, b): return (a[0]-b[0], a[1]-b[1], a[2]-b[2])
    def vdot(a, b): return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]
    def vcross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
    def vlen(a): return math.sqrt(vdot(a, a))

    up_hint = (0.0, 1.0, 0.0)
    if 11 in core_pos and 1 in core_pos:
        cand = vsub(core_pos[11], core_pos[1])
        if vlen(cand) > 1e-3:
            up_hint = normalize3(cand)

    # Identify finger bones and build parent->child links among them
    finger_meta = {}
    for pid in all_pids:
        fi = lookup_finger(pid)
        if fi is not None:
            finger_meta[pid] = fi
    if not finger_meta:
        return {}

    f_children = {pid: [] for pid in finger_meta}
    for pid in finger_meta:
        fpid = transforms[pid].m_Father.path_id if transforms[pid].m_Father else 0
        if fpid in finger_meta:
            f_children[fpid].append(pid)

    # Compute per-hand palm inward direction (downward from hand in T/A-pose)
    hand_basis = {}
    for side, fore_jb, hand_jb in (('r', 14, 15), ('l', 18, 19)):
        if fore_jb not in core_pos or hand_jb not in core_pos:
            continue
        ad = vsub(core_pos[hand_jb], core_pos[fore_jb])
        if vlen(ad) < 1e-4:
            continue
        arm_dir = normalize3(ad)
        # Palm faces perpendicular to arm_dir toward -up_hint (inward once arms drop down)
        neg_up = (-up_hint[0], -up_hint[1], -up_hint[2])
        proj = vdot(neg_up, arm_dir)
        palm = (neg_up[0] - arm_dir[0]*proj, neg_up[1] - arm_dir[1]*proj, neg_up[2] - arm_dir[2]*proj)
        if vlen(palm) < 1e-3:
            continue
        palm_dir = normalize3(palm)
        hand_basis[side] = (arm_dir, palm_dir)

    if not hand_basis:
        return {}

    # Topological order (parent before child) so each child inherits its parent's world delta
    depth_cache = {}
    def fdepth(pid):
        if pid in depth_cache:
            return depth_cache[pid]
        fpid = transforms[pid].m_Father.path_id if transforms[pid].m_Father else 0
        d = (fdepth(fpid) + 1) if fpid in finger_meta else 0
        depth_cache[pid] = d
        return d

    delta_world = {}  # pid -> 4x4 world delta matrix applied on left of orig world matrix
    curled_world = {}
    ident4 = [[1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]
    finger_angles = (math.radians(32.0), math.radians(44.0), math.radians(28.0))
    thumb_angles  = (math.radians(14.0), math.radians(22.0), math.radians(16.0))

    for pid in sorted(finger_meta.keys(), key=fdepth):
        side, kind, seg = finger_meta[pid]
        if side not in hand_basis:
            continue
        arm_dir, palm_dir = hand_basis[side]
        fpid = transforms[pid].m_Father.path_id if transforms[pid].m_Father else 0
        par_delta = delta_world.get(fpid, ident4)
        wm_orig = get_world(pid)
        wm_pre = mat4_mul(par_delta, wm_orig)
        piv = (wm_pre[0][3], wm_pre[1][3], wm_pre[2][3])

        # Finger segment direction in current curled space
        if f_children[pid]:
            c_wm = mat4_mul(par_delta, get_world(f_children[pid][0]))
            fd = vsub((c_wm[0][3], c_wm[1][3], c_wm[2][3]), piv)
            f_dir = normalize3(fd) if vlen(fd) > 1e-5 else arm_dir
        elif fpid in curled_world:
            p_wm = curled_world[fpid]
            fd = vsub(piv, (p_wm[0][3], p_wm[1][3], p_wm[2][3]))
            f_dir = normalize3(fd) if vlen(fd) > 1e-5 else arm_dir
        else:
            f_dir = arm_dir

        # Rotate f_dir toward palm_dir (or palm+arm blend for thumb) around cross(f_dir, target)
        if kind == 'thumb':
            target = normalize3((palm_dir[0]*0.7 + arm_dir[0]*0.3, palm_dir[1]*0.7 + arm_dir[1]*0.3, palm_dir[2]*0.7 + arm_dir[2]*0.3))
            ang = thumb_angles[min(seg, 2)]
        else:
            target = palm_dir
            ang = finger_angles[min(seg, 2)]
        axis = vcross(f_dir, target)
        if vlen(axis) > 1e-4:
            rot_m = rot_axis_angle_4x4(axis, ang, piv)
            tot_delta = mat4_mul(rot_m, par_delta)
        else:
            tot_delta = par_delta
        delta_world[pid] = tot_delta
        curled_world[pid] = mat4_mul(tot_delta, wm_orig)

    return curled_world


def extract_cbb(cbb_bytes, dst_bone_pos=None, outfit_idx: int = 0, enable_springs: bool = True, ctx=None):
    if ctx is None:
        ctx = load_cbb_context(cbb_bytes)
    env = ctx['env']
    transforms, get_world, get_go_name, map_bone_to_jsrf, lookup_exact_bone, lookup_finger = ctx['tr_cache']
    tex_by_id = ctx['tex_by_id']
    default_tex_id = ctx['default_tex_id']
    graffiti_tex = ctx['graffiti_tex']

    by_id = {o.path_id: o for o in env.objects}
    smr_pairs = select_outfit_smrs(env, transforms, get_go_name, outfit_idx=outfit_idx)
    if not smr_pairs:
        sys.exit('No SkinnedMeshRenderer found in .cbb')

    # Prioritize body/head meshes ahead of weapons/jetpacks so high-poly props never crowd out
    # the main character under JSRF's 65535 uint16 vertex limit.
    def smr_priority(pair):
        smr = pair[0]
        go = smr.m_GameObject.read() if smr.m_GameObject and smr.m_GameObject.path_id else None
        nm = (go.m_Name if go else '').lower()
        if any(k in nm for k in ('weapon', 'gun', 'sword', 'jetpack', 'boost', 'prop', 'board', 'bike', 'skate')):
            return 1
        return 0
    smr_pairs.sort(key=smr_priority)
    smrs = [p[0] for p in smr_pairs]

    spring_groups, pid_to_spring = (
        detect_spring_groups(smrs, transforms, get_go_name, map_bone_to_jsrf, lookup_exact_bone)
        if enable_springs else ([], {})
    )
    curled_worlds = compute_curled_finger_worlds(smrs, transforms, get_world, lookup_exact_bone, lookup_finger)

    # Merge meshes in world bind-pose space, tracking both core-bone skinning and spring-group skinning.
    all_verts = []          # list of (pos3, norm3, uv2, b0, b1, w0, sg_idx, sb0, sb1, sw0, spring_w)
    tris_by_tex_id = {}     # tex_path_id -> list of (i0, i1, i2)
    used_tex_order = []     # ordered list of tex_path_id (packed into <=10 slots via atlasing if >10)

    def register_tex(tid):
        if tid is None or tid not in tex_by_id:
            tid = default_tex_id
        if tid not in tris_by_tex_id:
            used_tex_order.append(tid)
            tris_by_tex_id[tid] = []
        return tid

    for smr, override_mats in smr_pairs:
        mesh = smr.m_Mesh.read()
        mh = MeshHandler(mesh)
        mh.process()
        if not mh.m_Vertices:
            continue

        bones = [b.path_id for b in smr.m_Bones]
        # Resolve the SMR GameObject's own Transform as fallback for unweighted/rigid accessories
        smr_tr_pid = 0
        smr_go = smr.m_GameObject.read() if smr.m_GameObject and smr.m_GameObject.path_id else None
        if smr_go is not None:
            for comp in getattr(smr_go, 'm_Component', []):
                cp = comp.component
                if cp and cp.path_id in transforms:
                    smr_tr_pid = cp.path_id
                    break
        smr_world = get_world(smr_tr_pid) if smr_tr_pid else [[1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]
        smr_jsrf_bone = map_bone_to_jsrf(smr_tr_pid) if smr_tr_pid else 1

        bindposes = [unity_mat4_to_list(bp) for bp in mesh.m_BindPose]
        bone_mats = []
        bone_norm_mats = []
        bone_jsrf = []
        bone_spring = []
        for idx, bpid in enumerate(bones):
            wm = curled_worlds.get(bpid) or get_world(bpid)
            bp = bindposes[idx] if idx < len(bindposes) else [[1 if i == j else 0 for j in range(4)] for i in range(4)]
            bm = mat4_mul(wm, bp)
            bone_mats.append(bm)
            # Unit-column 3x3 for normal skinning so tiny/huge bindpose scales (e.g. 1e-8) keep valid normals
            c0 = normalize3((bm[0][0], bm[1][0], bm[2][0]))
            c1 = normalize3((bm[0][1], bm[1][1], bm[2][1]))
            c2 = normalize3((bm[0][2], bm[1][2], bm[2][2]))
            bone_norm_mats.append(((c0[0], c1[0], c2[0]), (c0[1], c1[1], c2[1]), (c0[2], c1[2], c2[2])))
            bone_jsrf.append(map_bone_to_jsrf(bpid))
            bone_spring.append(pid_to_spring.get(bpid))

        base_v = len(all_verts)
        uvs = mh.m_UV0 if mh.m_UV0 else [(0.0, 0.0)] * len(mh.m_Vertices)
        norms = mh.m_Normals if mh.m_Normals else [(0.0, 1.0, 0.0)] * len(mh.m_Vertices)
        weights = mh.m_BoneWeights if mh.m_BoneWeights else None
        bone_indices = mh.m_BoneIndices if mh.m_BoneIndices else None

        for vi, v in enumerate(mh.m_Vertices):
            n = norms[vi] if vi < len(norms) else (0.0, 1.0, 0.0)
            uv = uvs[vi] if vi < len(uvs) else (0.0, 0.0)

            jsrf_w = {}
            spring_by_grp = {}  # g_idx -> {local_b: weight}
            if bone_indices and vi < len(bone_indices):
                bi_tuple = bone_indices[vi]
                if weights and vi < len(weights):
                    bw = weights[vi]
                else:
                    # 1-bone rigid skinning: Unity omits m_BoneWeights (implicit weight 1.0)
                    bw = (1.0,) * len(bi_tuple)
                pairs = []
                for w_val, bi in zip(bw, bi_tuple):
                    if w_val > 1e-4 and 0 <= bi < len(bone_mats):
                        pairs.append((w_val, bi))
                if pairs:
                    px = py = pz = 0.0
                    nx = ny = nz = 0.0
                    wsum = sum(w_val for w_val, _ in pairs)
                    for w_val, bi in pairs:
                        wn = w_val / wsum
                        vp = mat4_vec(bone_mats[bi], v, 1.0)
                        np_ = mat3_vec(bone_norm_mats[bi], n)
                        px += vp[0] * wn; py += vp[1] * wn; pz += vp[2] * wn
                        nx += np_[0] * wn; ny += np_[1] * wn; nz += np_[2] * wn
                        jb = bone_jsrf[bi]
                        jsrf_w[jb] = jsrf_w.get(jb, 0.0) + wn
                        sp = bone_spring[bi]
                        if sp is not None:
                            g_idx, l_idx = sp
                            d_g = spring_by_grp.setdefault(g_idx, {})
                            d_g[l_idx] = d_g.get(l_idx, 0.0) + wn
                    pos = (px, py, pz)
                    norm = normalize3((nx, ny, nz))
                else:
                    pos = mat4_vec(smr_world, v, 1.0)
                    norm = normalize3(mat4_vec(smr_world, n, 0.0))
                    jsrf_w[smr_jsrf_bone] = 1.0
            else:
                pos = mat4_vec(smr_world, v, 1.0)
                norm = normalize3(mat4_vec(smr_world, n, 0.0))
                jsrf_w[smr_jsrf_bone] = 1.0

            top = sorted(jsrf_w.items(), key=lambda kv: kv[1], reverse=True)[:2]
            if len(top) == 1:
                b0, b1, w0 = top[0][0], top[0][0], 1.0
            else:
                s = top[0][1] + top[1][1]
                b0, b1 = top[0][0], top[1][0]
                w0 = top[0][1] / s if s > 1e-6 else 1.0

            sg_idx, sb0, sb1, sw0, sp_w = -1, 0, 0, 1.0, 0.0
            if spring_by_grp:
                best_g, bdict = max(spring_by_grp.items(), key=lambda kv: sum(kv[1].values()))
                sp_w = sum(bdict.values())
                sg_idx = best_g
                stop = sorted(bdict.items(), key=lambda kv: kv[1], reverse=True)[:2]
                if len(stop) == 1:
                    sb0, sb1, sw0 = stop[0][0], stop[0][0], 1.0
                else:
                    ss = stop[0][1] + stop[1][1]
                    sb0, sb1 = stop[0][0], stop[1][0]
                    sw0 = stop[0][1] / ss if ss > 1e-6 else 1.0

            all_verts.append((pos, norm, (uv[0], 1.0 - uv[1]), b0, b1, w0, sg_idx, sb0, sb1, sw0, sp_w))

        mats = list(smr.m_Materials)
        sub_list = list(mh.get_triangles())
        # Detect Blender Solidify inverted-hull outline submeshes that aren't named "outline"
        # (e.g. "toon", "Material.001" on Miu Iruma / Angie Yonaga / Tsumugi Shirogane):
        # inward-pointing normals paired with an outward-pointing submesh of the same tri count
        # or same texture on the same SMR.
        skip_solidify = set()
        if len(sub_list) >= 2 and mh.m_Normals:
            sub_meta = []
            for si, sub in enumerate(sub_list):
                if len(sub) < 40:
                    continue
                mp = mats[si] if si < len(mats) else (mats[0] if mats else None)
                if override_mats and si < len(override_mats) and override_mats[si] in by_id:
                    mp = by_id[override_mats[si]]
                tid_s, mn_s = resolve_material_texture(mp, tex_by_id)
                vidx = {vi for t in sub if len(t) == 3 for vi in t}
                if not vidx:
                    continue
                inv_n = 1.0 / len(vidx)
                cx_s = sum(mh.m_Vertices[vi][0] for vi in vidx) * inv_n
                cy_s = sum(mh.m_Vertices[vi][1] for vi in vidx) * inv_n
                cz_s = sum(mh.m_Vertices[vi][2] for vi in vidx) * inv_n
                outw = sum(
                    (mh.m_Vertices[vi][0] - cx_s) * mh.m_Normals[vi][0] +
                    (mh.m_Vertices[vi][1] - cy_s) * mh.m_Normals[vi][1] +
                    (mh.m_Vertices[vi][2] - cz_s) * mh.m_Normals[vi][2]
                    for vi in vidx
                ) * inv_n
                sub_meta.append((si, mn_s.lower(), len(sub), tid_s, outw))
            pos_counts = {s[2] for s in sub_meta if s[4] > 0.001}
            for si, mn_low, ntri, tid_s, outw in sub_meta:
                # Require an exact triangle-count match with an outward submesh so hollow sleeves/
                # garments named "toon.002" (like Tsumugi's blazer) are never dropped.
                if outw < -0.002 and ntri in pos_counts:
                    skip_solidify.add(si)

        for sub_idx, sub in enumerate(sub_list):
            if sub_idx in skip_solidify:
                continue
            mat_pptr = mats[sub_idx] if sub_idx < len(mats) else (mats[0] if mats else None)
            if override_mats and sub_idx < len(override_mats) and override_mats[sub_idx] in by_id:
                mat_pptr = by_id[override_mats[sub_idx]]
            tid, mat_name = resolve_material_texture(mat_pptr, tex_by_id)
            if is_hidden_material(mat_pptr, mat_name, tid):
                continue
            tid = register_tex(tid)
            bucket = tris_by_tex_id[tid]
            # Fix submeshes whose triangle winding is inverted relative to their outward vertex
            # normals (e.g. Ribbon Girl Miku's Skirt submesh, which is 89.4% flipped -> inside-out).
            flip_winding = False
            if mh.m_Normals and len(sub) >= 16:
                step = max(1, len(sub) // 200)
                samp = sub[::step]
                neg_cnt = 0
                valid_cnt = 0
                for tri in samp:
                    if len(tri) != 3:
                        continue
                    va, vb, vc = mh.m_Vertices[tri[0]], mh.m_Vertices[tri[1]], mh.m_Vertices[tri[2]]
                    e1x, e1y, e1z = vb[0] - va[0], vb[1] - va[1], vb[2] - va[2]
                    e2x, e2y, e2z = vc[0] - va[0], vc[1] - va[1], vc[2] - va[2]
                    fx, fy, fz = e1y*e2z - e1z*e2y, e1z*e2x - e1x*e2z, e1x*e2y - e1y*e2x
                    na, nb, nc = mh.m_Normals[tri[0]], mh.m_Normals[tri[1]], mh.m_Normals[tri[2]]
                    if fx*(na[0]+nb[0]+nc[0]) + fy*(na[1]+nb[1]+nc[1]) + fz*(na[2]+nb[2]+nc[2]) < 0.0:
                        neg_cnt += 1
                    valid_cnt += 1
                if valid_cnt > 0 and (neg_cnt / valid_cnt) > 0.75:
                    flip_winding = True
            for tri in sub:
                if len(tri) == 3:
                    if flip_winding:
                        bucket.append((base_v + tri[0], base_v + tri[2], base_v + tri[1]))
                    else:
                        bucket.append((base_v + tri[0], base_v + tri[1], base_v + tri[2]))

    # Collect canonical .cbb bone world positions for each JSRF bone 1..19.
    # For bone 1 (hips), prefer a non-origin bone so prefab roots at (0,0,0) (named 'root',
    # 'armature', or the character's own name like 'riley') never shadow real hips; if bone 1
    # is absent (e.g. rigs whose only hips bone is named 'root' at hip height), fall back to bone 0.
    src_bone_world = {}
    root_bone_world = None
    for smr in smrs:
        for b in smr.m_Bones:
            bpid = b.path_id
            jb = lookup_exact_bone(bpid)
            if jb is None:
                continue
            wm = get_world(bpid)
            wp = (wm[0][3], wm[1][3], wm[2][3])
            if jb == 0:
                if root_bone_world is None:
                    root_bone_world = wp
                continue
            if jb == 1:
                bn_low = get_go_name(bpid).lower().strip()
                is_sided_hip = bn_low.endswith(('_l', '_r', '.l', '.r', 'left', 'right'))
                if is_sided_hip:
                    continue
                if 1 not in src_bone_world:
                    src_bone_world[1] = wp
                else:
                    cur = src_bone_world[1]
                    if (cur[0]*cur[0] + cur[1]*cur[1] + cur[2]*cur[2]) < 1e-4 and (wp[0]*wp[0] + wp[1]*wp[1] + wp[2]*wp[2]) >= 1e-4:
                        src_bone_world[1] = wp
            elif jb not in src_bone_world:
                src_bone_world[jb] = wp
    if 1 not in src_bone_world and root_bone_world is not None:
        if (root_bone_world[0]**2 + root_bone_world[1]**2 + root_bone_world[2]**2) > 1e-3:
            src_bone_world[1] = root_bone_world

    def vsub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
    def vdot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
    def vcross(a, b): return (a[1]*b[2] - a[2]*b[1], a[2]*b[0] - a[0]*b[2], a[0]*b[1] - a[1]*b[0])
    def vlen(a): return math.sqrt(vdot(a, a))

    # Build an orthonormal frame (left_vec -> +X, up_vec -> +Y, fwd_vec -> +Z) directly from the
    # skeleton's actual world bone positions so 90-deg Z-up or backwards prefabs align automatically.
    up_vec = (0.0, 1.0, 0.0)
    if 11 in src_bone_world and 4 in src_bone_world and 7 in src_bone_world:
        mid_foot = tuple((src_bone_world[4][i] + src_bone_world[7][i]) * 0.5 for i in range(3))
        cand = vsub(src_bone_world[11], mid_foot)
        if vlen(cand) > 1e-3:
            up_vec = normalize3(cand)
    elif 11 in src_bone_world and 1 in src_bone_world:
        cand = vsub(src_bone_world[11], src_bone_world[1])
        if vlen(cand) > 1e-3:
            up_vec = normalize3(cand)

    # JSRF +X is character's LEFT (bone 5/17 = Left, bone 2/13 = Right).
    left_vec = (-1.0, 0.0, 0.0)
    for l_id, r_id in ((17, 13), (5, 2), (16, 12), (7, 4)):
        if l_id in src_bone_world and r_id in src_bone_world:
            cand = vsub(src_bone_world[l_id], src_bone_world[r_id])
            if vlen(cand) > 1e-3:
                left_vec = normalize3(cand)
                break
    # Orthogonalize: fwd = normalize(cross(left, up)), then left = cross(up, fwd)
    fwd_raw = vcross(left_vec, up_vec)
    if vlen(fwd_raw) < 1e-4:
        fwd_vec = (0.0, 0.0, -1.0)
    else:
        fwd_vec = normalize3(fwd_raw)
    left_vec = normalize3(vcross(up_vec, fwd_vec))

    def rot_to_canonical(v):
        return (vdot(v, left_vec), vdot(v, up_vec), vdot(v, fwd_vec))

    canon_bones = {jb: rot_to_canonical(p) for jb, p in src_bone_world.items()}
    canon_pts = [rot_to_canonical(v[0]) for v in all_verts]
    xs = [p[0] for p in canon_pts]
    ys = [p[1] for p in canon_pts]
    zs = [p[2] for p in canon_pts]
    ymin, ymax = min(ys), max(ys)
    full_height = max(ymax - ymin, 0.1)
    fallback_scale = 14.0 / full_height

    # Prefer full skeleton span (foot -> head) for scale; clamp to sensible bounds around fallback_scale.
    scale = fallback_scale
    if dst_bone_pos:
        if 11 in canon_bones and 4 in canon_bones and 7 in canon_bones:
            src_span = canon_bones[11][1] - 0.5 * (canon_bones[4][1] + canon_bones[7][1])
            dst_span = dst_bone_pos[11][1] - 0.5 * (dst_bone_pos[4][1] + dst_bone_pos[7][1])
            if src_span > full_height * 0.25:
                scale = dst_span / src_span
        elif 11 in canon_bones and 1 in canon_bones:
            src_torso = canon_bones[11][1] - canon_bones[1][1]
            dst_torso = dst_bone_pos[11][1] - dst_bone_pos[1][1]
            if src_torso > full_height * 0.15:
                scale = dst_torso / src_torso
    scale = max(fallback_scale * 0.55, min(fallback_scale * 1.45, scale))

    if 2 in canon_bones and 5 in canon_bones:
        cx = 0.5 * (canon_bones[2][0] + canon_bones[5][0])
        cz = 0.5 * (canon_bones[2][2] + canon_bones[5][2])
    elif 1 in canon_bones:
        cx, cz = canon_bones[1][0], canon_bones[1][2]
    else:
        cx, cz = (min(xs) + max(xs)) * 0.5, (min(zs) + max(zs)) * 0.5

    # Continuous C^0 piecewise-linear vertical alignment across [ankle -> hips -> head] so
    # characters with long anime legs / short torsos (e.g. Ibuki Mioda, Komaru Naegi) align
    # their elbows, shoulders, knees, and head with JSRF's animation pivots without seam tears
    # or distorting head/foot proportions.
    use_pw_y = False
    uf = uh = ut = dh = leg_ratio = torso_ratio = 0.0
    if dst_bone_pos and 1 in canon_bones and 11 in canon_bones and 4 in canon_bones and 7 in canon_bones:
        uf = (0.5 * (canon_bones[4][1] + canon_bones[7][1]) - ymin) * scale
        uh = (canon_bones[1][1] - ymin) * scale
        ut = (canon_bones[11][1] - ymin) * scale
        df = 0.5 * (dst_bone_pos[4][1] + dst_bone_pos[7][1])
        dh = dst_bone_pos[1][1]
        dt = dst_bone_pos[11][1]
        if (uh - uf) > 2.0 and (ut - uh) > 1.5:
            leg_ratio = max(0.72, min(1.38, (dh - df) / (uh - uf)))
            torso_ratio = max(0.72, min(1.45, (dt - dh) / (ut - uh)))
            use_pw_y = True

    def to_jsrf_space(p):
        cp = rot_to_canonical(p)
        uy = (cp[1] - ymin) * scale
        if use_pw_y:
            if uy < uf:
                y_out = dh - (uh - uf) * leg_ratio - (uf - uy)
            elif uy < uh:
                y_out = dh - (uh - uy) * leg_ratio
            elif uy <= ut:
                y_out = dh + (uy - uh) * torso_ratio
            else:
                y_out = dh + (ut - uh) * torso_ratio + (uy - ut)
        else:
            y_out = uy
        return ((cp[0] - cx) * scale, y_out, (cp[2] - cz) * scale)

    src_pos = {jb: to_jsrf_space(p) for jb, p in src_bone_world.items()}
    if 1 not in src_pos and 2 in src_pos and 5 in src_pos:
        src_pos[1] = (
            0.5 * (src_pos[2][0] + src_pos[5][0]),
            0.5 * (src_pos[2][1] + src_pos[5][1]),
            0.5 * (src_pos[2][2] + src_pos[5][2]),
        )

    # Compute per-bone bind-pose retargeting rotations (e.g. A/T-pose arms -> JSRF arms-down).
    # For arms, decompose rotation into XY-plane drop followed by Z-pitch so palms stay facing
    # inward (thumbs forward) with zero axial twist, and add slight outward clearance so hands
    # rest cleanly outside blazers, hoodies, and skirts.
    ident3 = ((1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
    bone_rot = {jb: ident3 for jb in range(20)}
    if dst_bone_pos:
        for jb, ch in JSRF_BONE_CHILD.items():
            if jb in src_pos and ch in src_pos and jb in dst_bone_pos and ch in dst_bone_pos:
                sp, sc = src_pos[jb], src_pos[ch]
                dp, dc = dst_bone_pos[jb], dst_bone_pos[ch]
                u = (sc[0] - sp[0], sc[1] - sp[1], sc[2] - sp[2])
                vx, vy, vz = dc[0] - dp[0], dc[1] - dp[1], dc[2] - dp[2]
                if jb in (13, 14):
                    vx -= 0.24 if jb == 13 else 0.10
                elif jb in (17, 18):
                    vx += 0.24 if jb == 17 else 0.10
                if jb in (13, 14, 17, 18):
                    # First rotate strictly in XY plane (around Z axis) so palms never roll/twist,
                    # then pitch cleanly to match Gum's slight forward elbow/hand offset.
                    v_xy = (vx, vy, 0.0)
                    r_xy = rot_between((u[0], u[1], 0.0), v_xy)
                    u_mid = mat3_vec(r_xy, u)
                    r_z = rot_between(u_mid, (vx, vy, vz))
                    bone_rot[jb] = mat3_mul(r_z, r_xy)
                else:
                    bone_rot[jb] = rot_between(u, (vx, vy, vz))
        for leaf, par in JSRF_BONE_PARENT.items():
            # Hands follow forearm rotation; head & feet stay upright.
            if leaf in (15, 19):
                bone_rot[leaf] = bone_rot[par]

    # Build continuous forward-kinematics (FK) bone positions anchored at hips (bone 1) so
    # torso, collar, shoulder, neck, and head seams stay 100% watertight while A/T-pose arms
    # and legs still hinge smoothly into JSRF's bind pose.
    fk_pos = {}
    if dst_bone_pos:
        if 1 in src_pos and 1 in dst_bone_pos:
            fk_pos[1] = dst_bone_pos[1]
        parent_of = {jb: par for jb, par in JSRF_TREE_ORDER}
        for jb, par in JSRF_TREE_ORDER[1:]:
            if jb not in src_pos:
                continue
            anc = par
            while anc and anc not in fk_pos:
                anc = parent_of.get(anc, 0)
            if anc and anc in fk_pos and anc in src_pos:
                rel = (src_pos[jb][0] - src_pos[anc][0], src_pos[jb][1] - src_pos[anc][1], src_pos[jb][2] - src_pos[anc][2])
                rrel = mat3_vec(bone_rot[anc], rel)
                fk_pos[jb] = (fk_pos[anc][0] + rrel[0], fk_pos[anc][1] + rrel[1], fk_pos[anc][2] + rrel[2])
            elif jb in dst_bone_pos:
                fk_pos[jb] = dst_bone_pos[jb]

    def retarget_point(p, jb):
        if dst_bone_pos and jb in src_pos and jb in fk_pos:
            sp, fp = src_pos[jb], fk_pos[jb]
            d = (p[0] - sp[0], p[1] - sp[1], p[2] - sp[2])
            rd = mat3_vec(bone_rot[jb], d)
            return (fp[0] + rd[0], fp[1] + rd[1], fp[2] + rd[2])
        return p

    scaled_verts = []
    vert_spring_meta = []  # (sg_idx, sb0, sb1, sw0, sp_w)
    for pos, norm, uv, b0, b1, w0, sg_idx, sb0, sb1, sw0, sp_w in all_verts:
        p = to_jsrf_space(pos)
        n = normalize3(rot_to_canonical(norm))
        p0 = retarget_point(p, b0)
        n0 = mat3_vec(bone_rot.get(b0, ident3), n)
        if b0 == b1 or w0 >= 0.9999:
            fp, fn = p0, normalize3(n0)
        else:
            p1 = retarget_point(p, b1)
            n1 = mat3_vec(bone_rot.get(b1, ident3), n)
            w1 = 1.0 - w0
            fp = (p0[0] * w0 + p1[0] * w1, p0[1] * w0 + p1[1] * w1, p0[2] * w0 + p1[2] * w1)
            fn = normalize3((n0[0] * w0 + n1[0] * w1, n0[1] * w0 + n1[1] * w1, n0[2] * w0 + n1[2] * w1))
        scaled_verts.append((fp, fn, uv, b0, b1, w0))
        vert_spring_meta.append((sg_idx, sb0, sb1, sw0, sp_w))

    # Cull triangles whose 7 UV sample points (3 corners, 3 edge midpoints, centroid) all lie inside
    # a fully transparent alpha==0 cutout void (e.g. VRoid placeholder skirt cones / wing borders /
    # face decal quads), so JSRF's solid-black extruded outline pass (DrawSecondBufferScaled) does
    # not render opaque dark shells around invisible cutout geometry.
    try:
        import numpy as _np
        for tid in list(used_tex_order):
            sub_tris = tris_by_tex_id.get(tid)
            if not sub_tris or tid not in tex_by_id:
                continue
            alpha_ch = _np.array(tex_by_id[tid].image.convert('RGBA'))[:, :, 3]
            if int(alpha_ch.min()) >= 32:
                continue
            th, tw = alpha_ch.shape
            kept_tris = []
            wm1, hm1 = tw - 1, th - 1
            for t in sub_tris:
                u0, v0 = scaled_verts[t[0]][2]
                u1, v1 = scaled_verts[t[1]][2]
                u2, v2 = scaled_verts[t[2]][2]
                pts_uv = (
                    (u0, v0), (u1, v1), (u2, v2),
                    (0.5 * (u0 + u1), 0.5 * (v0 + v1)),
                    (0.5 * (u1 + u2), 0.5 * (v1 + v2)),
                    (0.5 * (u2 + u0), 0.5 * (v2 + v0)),
                    ((u0 + u1 + u2) / 3.0, (v0 + v1 + v2) / 3.0),
                )
                vis = False
                for su, sv in pts_uv:
                    px = int((su % 1.0) * wm1)
                    py = int((sv % 1.0) * hm1)
                    if alpha_ch[py, px] >= 32:
                        vis = True
                        break
                if vis:
                    kept_tris.append(t)
            tris_by_tex_id[tid] = kept_tris
    except ImportError:
        pass

    # If the character uses >10 textures (JSRF LoadedCharacter::textureKeys limit), keep the
    # 8 highest-triangle-count textures at full resolution and pack the rest into 1-2 atlas pages.
    used_tex_order = [tid for tid in used_tex_order if tris_by_tex_id.get(tid)]
    atlas_imgs = {}
    if len(used_tex_order) > 10:
        ranked = sorted(used_tex_order, key=lambda tid: -len(tris_by_tex_id[tid]))
        kept = ranked[:8]
        overflow = ranked[8:]
        # Split overflow into 1 atlas page (<=9) or 2 atlas pages (up to 32 extra textures)
        if len(overflow) <= 9:
            pages = [overflow]
        else:
            half = (len(overflow) + 1) // 2
            pages = [overflow[:half], overflow[half:]]

        for page_idx, page_tids in enumerate(pages):
            grid = max(2, math.ceil(math.sqrt(len(page_tids))))
            atlas_size = 512
            tile_px = atlas_size // grid
            atlas = Image.new('RGBA', (atlas_size, atlas_size), (0, 0, 0, 0))
            atlas_key = f'__atlas_{page_idx}'
            atlas_tris = []
            for slot_i, tid in enumerate(page_tids):
                r, c_col = divmod(slot_i, grid)
                src_im = (tex_by_id[tid].image if tid in tex_by_id else graffiti_tex.image).convert('RGBA')
                atlas.paste(src_im.resize((tile_px, tile_px), Image.LANCZOS), (c_col * tile_px, r * tile_px))
                # Check if UVs for this texture stay in [0, 1] (clamp) vs tile outside [0, 1] (wrap)
                sub_tris = tris_by_tex_id[tid]
                u_min = min(scaled_verts[vi][2][0] for t in sub_tris for vi in t)
                u_max = max(scaled_verts[vi][2][0] for t in sub_tris for vi in t)
                v_min = min(scaled_verts[vi][2][1] for t in sub_tris for vi in t)
                v_max = max(scaled_verts[vi][2][1] for t in sub_tris for vi in t)
                clamp_uv = (u_min >= -0.05 and u_max <= 1.05 and v_min >= -0.05 and v_max <= 1.05)

                vdup = {}
                inv_g = 1.0 / grid
                for a, b, c_i in sub_tris:
                    nt = []
                    for vi in (a, b, c_i):
                        nvi = vdup.get(vi)
                        if nvi is None:
                            fp, fn, (u, v), b0, b1, w0 = scaled_verts[vi]
                            if clamp_uv:
                                uu = max(0.0, min(1.0, u))
                                vv = max(0.0, min(1.0, v))
                            else:
                                uu = u % 1.0
                                vv = v % 1.0
                            au = (c_col + 0.02 + uu * 0.96) * inv_g
                            av = (r + 0.02 + vv * 0.96) * inv_g
                            nvi = len(scaled_verts)
                            scaled_verts.append((fp, fn, (au, av), b0, b1, w0))
                            vert_spring_meta.append(vert_spring_meta[vi])
                            vdup[vi] = nvi
                        nt.append(nvi)
                    atlas_tris.append((nt[0], nt[1], nt[2]))
            atlas_imgs[atlas_key] = atlas
            tris_by_tex_id[atlas_key] = atlas_tris
            kept.append(atlas_key)
        used_tex_order = kept

    # Split spring-weighted triangles into Section 7 spring groups, keeping body triangles in Section 1.
    body_tris_by_tex = {tid: [] for tid in used_tex_order}
    spring_tris_by_grp = [{tid: [] for tid in used_tex_order} for _ in spring_groups]
    for tid in used_tex_order:
        for t in tris_by_tex_id[tid]:
            a, b, c = t
            # Assign triangle to a spring group if >=2 of its vertices (or total spring weight >= 1.2)
            # are weighted to that group
            g_weights = {}
            for vi in t:
                sg_idx, _, _, _, sp_w = vert_spring_meta[vi]
                if sg_idx >= 0 and sp_w >= 0.45:
                    g_weights[sg_idx] = g_weights.get(sg_idx, 0.0) + sp_w
            if g_weights:
                best_g, gw = max(g_weights.items(), key=lambda kv: kv[1])
                if gw >= 0.9:
                    spring_tris_by_grp[best_g][tid].append(t)
                    continue
            body_tris_by_tex[tid].append(t)

    # Build final body tex_groups (compacting & decimating if >65535 verts) and spring groups
    tex_imgs = [
        atlas_imgs[tid] if tid in atlas_imgs else (tex_by_id[tid].image if tid in tex_by_id else graffiti_tex.image)
        for tid in used_tex_order
    ]
    body_tex_groups = []
    for tex_idx, tid in enumerate(used_tex_order):
        if body_tris_by_tex[tid]:
            body_tex_groups.append((tex_idx, body_tris_by_tex[tid]))
    body_verts, body_tex_groups = compact_and_decimate_mesh(scaled_verts, body_tex_groups, max_verts=65000)
    if not body_verts or not body_tex_groups:
        sys.exit('No body geometry extracted from .cbb')

    built_springs = []  # list of (bone_defs, local_verts, local_tex_groups)
    for g_idx, grp in enumerate(spring_groups):
        if not any(spring_tris_by_grp[g_idx][tid] for tid in used_tex_order):
            continue
        # Compute bind-space positions of each bone in this spring group (retargeted via its parentBodyBone)
        b_positions = []
        for pid, lpar, parent_body in grp:
            wm = get_world(pid)
            wp = (wm[0][3], wm[1][3], wm[2][3])
            bp = retarget_point(to_jsrf_space(wp), parent_body)
            b_positions.append(bp)
        bone_defs = []
        for j, (pid, lpar, parent_body) in enumerate(grp):
            bp = b_positions[j]
            # Find child for restDir
            child_idx = next((c for c in range(j + 1, len(grp)) if grp[c][1] == j), -1)
            if child_idx >= 0:
                rdir = normalize3(vsub(b_positions[child_idx], bp))
            elif lpar >= 0:
                rdir = normalize3(vsub(bp, b_positions[lpar]))
            else:
                rdir = (0.0, -1.0, 0.0)
            length = vlen(vsub(bp, b_positions[lpar])) if lpar >= 0 else 0.0
            grav, damp, stiff = spring_physics_params(get_go_name(pid).lower())
            bone_defs.append((lpar, parent_body, bp, rdir, length, grav, damp, stiff))

        # Compact vertices used by this spring group's triangles
        vmap = {}
        local_verts = []
        local_tex_groups = []

        def chain_root_of(b_idx: int) -> int:
            cur = b_idx
            while cur >= 0 and grp[cur][1] >= 0:
                cur = grp[cur][1]
            return cur

        def nearest_group_bone(pos3) -> int:
            best_j = 0
            best_d2 = 1e30
            for j, bp in enumerate(b_positions):
                dx = pos3[0] - bp[0]; dy = pos3[1] - bp[1]; dz = pos3[2] - bp[2]
                d2 = dx * dx + dy * dy + dz * dz
                if d2 < best_d2:
                    best_d2 = d2
                    best_j = j
            return best_j

        for tex_idx, tid in enumerate(used_tex_order):
            raw_tris = spring_tris_by_grp[g_idx][tid]
            if not raw_tris:
                continue
            remapped = []
            for a, b, c in raw_tris:
                # Body-boundary vertices bind to the chain root (waist/collar); vertices from an
                # adjacent spring group (e.g. neighboring skirt panel) bind to the nearest bone in
                # this group so skirt hems stay closed instead of pinning to the waist.
                tri_root = 0
                for vi in (a, b, c):
                    v_sg, sb0, _, _, _ = vert_spring_meta[vi]
                    if v_sg == g_idx:
                        tri_root = chain_root_of(sb0)
                        break
                nt = []
                for vi in (a, b, c):
                    v_sg, sb0, sb1, sw0, _ = vert_spring_meta[vi]
                    if v_sg != g_idx:
                        fp_v = scaled_verts[vi][0]
                        fb = nearest_group_bone(fp_v) if v_sg >= 0 else tri_root
                        key = (vi, fb)
                    else:
                        fb = -1
                        key = (vi, -1)
                    if key not in vmap:
                        fp, fn, uv, _, _, _ = scaled_verts[vi]
                        if v_sg != g_idx:
                            sb0, sb1, sw0 = fb, fb, 1.0
                        vmap[key] = len(local_verts)
                        local_verts.append((fp, fn, uv, sb0, sb1, sw0))
                    nt.append(vmap[key])
                remapped.append((nt[0], nt[1], nt[2]))
            local_tex_groups.append((tex_idx, remapped))
        if local_verts and local_tex_groups:
            if len(local_verts) > 65000:
                local_verts, local_tex_groups = compact_and_decimate_mesh(local_verts, local_tex_groups, max_verts=65000)
            if local_verts and local_tex_groups:
                built_springs.append((bone_defs, local_verts, local_tex_groups))

    return body_verts, tex_imgs, body_tex_groups, built_springs, (graffiti_tex.image if graffiti_tex else None)


def compact_and_decimate_mesh(verts, tex_groups, max_verts: int = 65000):
    """Compacts referenced vertices and, if still above max_verts (JSRF uint16 index limit),
    welds exact seams and then applies fast spatial-grid vertex clustering preserving
    material (tex_idx), primary bone (b0), and UV island boundaries."""
    used = set()
    for _, tris in tex_groups:
        for a, b, c in tris:
            used.add(a); used.add(b); used.add(c)
    if not used:
        return [], []
    if len(used) < len(verts):
        old_to_new = {}
        new_verts = []
        for idx in sorted(used):
            old_to_new[idx] = len(new_verts)
            new_verts.append(verts[idx])
        new_groups = []
        for ti, tris in tex_groups:
            nt = [(old_to_new[a], old_to_new[b], old_to_new[c]) for a, b, c in tris]
            if nt:
                new_groups.append((ti, nt))
        verts, tex_groups = new_verts, new_groups

    if len(verts) <= max_verts:
        return verts, tex_groups

    # Pass 1: weld vertices with matching position, UV, and bone skinning (averages normals)
    key_to_id = {}
    acc = []
    remap = [0] * len(verts)
    for i, (pos, norm, uv, b0, b1, w0) in enumerate(verts):
        key = (
            round(pos[0], 3), round(pos[1], 3), round(pos[2], 3),
            round(uv[0], 3), round(uv[1], 3),
            b0, b1, round(w0, 2),
        )
        cid = key_to_id.get(key)
        if cid is None:
            cid = len(acc)
            key_to_id[key] = cid
            acc.append([pos[0], pos[1], pos[2], norm[0], norm[1], norm[2], uv[0], uv[1], b0, b1, w0, 1])
        else:
            a = acc[cid]
            a[0] += pos[0]; a[1] += pos[1]; a[2] += pos[2]
            a[3] += norm[0]; a[4] += norm[1]; a[5] += norm[2]
            a[6] += uv[0]; a[7] += uv[1]
            a[11] += 1
        remap[i] = cid

    w_verts = []
    for px, py, pz, nx, ny, nz, u, v, b0, b1, w0, cnt in acc:
        inv_c = 1.0 / cnt
        w_verts.append((
            (px * inv_c, py * inv_c, pz * inv_c),
            normalize3((nx, ny, nz)),
            (u * inv_c, v * inv_c),
            b0, b1, w0,
        ))
    w_groups = []
    for ti, tris in tex_groups:
        nt = []
        for a, b, c in tris:
            na, nb, nc = remap[a], remap[b], remap[c]
            if na != nb and nb != nc and nc != na:
                nt.append((na, nb, nc))
        if nt:
            w_groups.append((ti, nt))
    verts, tex_groups = w_verts, w_groups

    if len(verts) <= max_verts:
        return verts, tex_groups

    # Pass 2: adaptive spatial-grid vertex clustering preserving (tex_idx, primary_bone, UV cells)
    import numpy as np
    n = len(verts)
    pos_arr = np.array([v[0] for v in verts], dtype=np.float32)
    norm_arr = np.array([v[1] for v in verts], dtype=np.float32)
    uv_arr = np.array([v[2] for v in verts], dtype=np.float32)
    b0_arr = np.array([v[3] for v in verts], dtype=np.int64)
    tex_arr = np.zeros(n, dtype=np.int64)
    for ti, tris in tex_groups:
        for a, b, c in tris:
            tex_arr[a] = ti; tex_arr[b] = ti; tex_arr[c] = ti

    pmin = pos_arr.min(axis=0)
    uv_u = np.clip(np.floor(uv_arr[:, 0] * 8.0).astype(np.int64), -128, 127) & 0xFF
    uv_v = np.clip(np.floor(uv_arr[:, 1] * 8.0).astype(np.int64), -128, 127) & 0xFF

    def cluster_at(eps: float, keep_uv: bool = True):
        q = np.floor((pos_arr - pmin) / eps).astype(np.int64)
        tag = (tex_arr << 22) | (b0_arr << 16)
        if keep_uv:
            tag = tag | (uv_u << 8) | uv_v
        qkey = (q[:, 0] << 40) | ((q[:, 1] & 0xFFFFF) << 20) | (q[:, 2] & 0xFFFFF)
        keys = np.stack([tag, qkey], axis=1)
        _, first_idx, inv = np.unique(keys, axis=0, return_index=True, return_inverse=True)
        return first_idx, inv

    target = min(max_verts, 62000)
    lo, hi = 0.005, 1.5
    keep_uv = True
    fi_hi, inv_hi = cluster_at(hi, keep_uv=True)
    if len(fi_hi) > max_verts:
        keep_uv = False
        fi_hi, inv_hi = cluster_at(hi, keep_uv=False)
    best_first, best_inv = fi_hi, inv_hi

    for _ in range(12):
        mid = 0.5 * (lo + hi)
        fi, inv = cluster_at(mid, keep_uv=keep_uv)
        if len(fi) <= target:
            best_first, best_inv = fi, inv
            hi = mid
        else:
            lo = mid

    m = len(best_first)
    counts = np.bincount(best_inv, minlength=m).astype(np.float32)
    inv_cnt = 1.0 / np.maximum(counts, 1.0)
    new_pos = np.stack([np.bincount(best_inv, weights=pos_arr[:, k], minlength=m) * inv_cnt for k in range(3)], axis=1)
    new_nrm = np.stack([np.bincount(best_inv, weights=norm_arr[:, k], minlength=m) for k in range(3)], axis=1)
    nlen = np.linalg.norm(new_nrm, axis=1, keepdims=True)
    new_nrm = np.where(nlen > 1e-6, new_nrm / np.maximum(nlen, 1e-6), np.array([[0.0, 1.0, 0.0]], dtype=np.float32))
    new_uv = np.stack([np.bincount(best_inv, weights=uv_arr[:, k], minlength=m) * inv_cnt for k in range(2)], axis=1)

    c_verts = []
    for ci in range(m):
        rep = verts[int(best_first[ci])]
        c_verts.append((
            (float(new_pos[ci, 0]), float(new_pos[ci, 1]), float(new_pos[ci, 2])),
            (float(new_nrm[ci, 0]), float(new_nrm[ci, 1]), float(new_nrm[ci, 2])),
            (float(new_uv[ci, 0]), float(new_uv[ci, 1])),
            rep[3], rep[4], rep[5],
        ))
    inv_list = best_inv.tolist()
    c_groups = []
    for ti, tris in tex_groups:
        nt = []
        for a, b, c in tris:
            na, nb, nc = inv_list[a], inv_list[b], inv_list[c]
            if na != nb and nb != nc and nc != na:
                nt.append((na, nb, nc))
        if nt:
            c_groups.append((ti, nt))
    return compact_and_decimate_mesh(c_verts, c_groups, max_verts=max_verts)


# ---- JSRF FileSection & MDLB packing -------------------------------------------------------

def unpack_file_section(data: bytes):
    cnt = struct.unpack_from('<I', data, 4)[0]
    entries = []
    off = 0x10
    for _ in range(cnt):
        e_off, e_nxt, e_sz = struct.unpack_from('<III', data, off)
        entries.append(data[e_off : e_off + e_sz] if e_sz else b'')
        off = e_nxt
    return entries


def align16(n: int) -> int:
    return (n + 15) & ~15


def pack_file_section(entries: list[bytes]) -> bytes:
    cnt = len(entries)
    # Header (16 bytes) + cnt entries (16 bytes each)
    hdr_size = align16(16 + cnt * 16)
    offsets = []
    cur = hdr_size
    for e in entries:
        if e:
            offsets.append((cur, len(e)))
            cur = align16(cur + len(e))
        else:
            offsets.append((0, 0))
    out = bytearray(cur)
    struct.pack_into('<4I', out, 0, 0, cnt, 0, 0)
    for i, (e_off, e_sz) in enumerate(offsets):
        nxt = (16 + (i + 1) * 16) if i + 1 < cnt else 0
        struct.pack_into('<4I', out, 16 + i * 16, e_off, nxt, e_sz, 0)
        if e_sz:
            out[e_off : e_off + e_sz] = entries[i]
    return bytes(out)


_SWIZZLE_LUT: dict[int, object] = {}


def swizzle_bgra(raw: bytes, size: int) -> bytes:
    """Morton-swizzles a square size x size 32-bit BGRA8 image for Xbox D3DFMT_A8R8G8B8 (0x06)."""
    try:
        import numpy as np
        lut = _SWIZZLE_LUT.get(size)
        if lut is None:
            idx = np.arange(size, dtype=np.uint32)
            mx = np.zeros(size, dtype=np.uint32)
            bit = 0
            tmp = idx.copy()
            while np.any(tmp):
                mx |= (tmp & 1) << (2 * bit)
                tmp >>= 1
                bit += 1
            my = mx << 1
            lut = (my[:, None] | mx[None, :]).ravel()
            _SWIZZLE_LUT[size] = lut
        src = np.frombuffer(raw, dtype=np.uint32)
        dst = np.empty_like(src)
        dst[lut] = src
        return dst.tobytes()
    except ImportError:
        pass
    lut = _SWIZZLE_LUT.get(-size)
    if lut is None:
        mx = [0] * size
        my = [0] * size
        for i in range(size):
            v = i
            ox = 0
            bit = 1
            while v:
                if v & 1:
                    ox |= bit
                v >>= 1
                bit <<= 2
            mx[i] = ox
            my[i] = ox << 1
        lut = (mx, my)
        _SWIZZLE_LUT[-size] = lut
    mx, my = lut
    out = bytearray(len(raw))
    mv_in = memoryview(raw)
    mv_out = memoryview(out)
    for y in range(size):
        oy = my[y]
        row = y * size
        for x in range(size):
            si = (row + x) * 4
            di = (oy | mx[x]) * 4
            mv_out[di:di+4] = mv_in[si:si+4]
    return bytes(out)


def encode_texture_record(img: Image.Image, tex_key: int, size: int = 512, swizzled_cache: dict | None = None) -> bytes:
    """Encodes a PIL Image as a JSRF TextureRecord (32-byte header + Morton-swizzled 32-bit BGRA8)."""
    ckey = (id(img), size)
    raw = swizzled_cache.get(ckey) if swizzled_cache is not None else None
    if raw is None:
        rgba = img.convert('RGBA')
        # VRoid cutout textures (e.g. Kyu's slippers) can have minimum alpha = 1 instead of 0.
        has_cutout = rgba.getchannel('A').getextrema()[0] < 16
        im = rgba.resize((size, size), Image.LANCZOS)
        if has_cutout:
            # Clean Lanczos alpha ringing below 96 to 0 so JSRF's a > 0 alpha test has crisp cutout edges.
            try:
                import numpy as _np
                arr = _np.array(im, copy=True)
                arr[arr[:, :, 3] < 96, 3] = 0
                im = Image.fromarray(arr, 'RGBA')
            except ImportError:
                pass
        raw = swizzle_bgra(im.tobytes('raw', 'BGRA'), size)
        if swizzled_cache is not None:
            swizzled_cache[ckey] = raw
    hdr = struct.pack('<8I', tex_key, 0, 0, 0, 0, size, 0x00000006, 1)
    return hdr + raw


def patch_mdlb_part20(base_mdlb: bytes, verts, body_tex_groups) -> bytes:
    """Replaces part 20 (the visual skinned mesh) of a base character's MDLB (nparts=21)
    with the converted vertices and per-texture triangle groups, keeping bones 0..19 intact."""
    magic, nparts = struct.unpack_from('<4sI', base_mdlb, 0)
    assert magic == b'MDLB' and nparts == 21, f'Unexpected base MDLB: {magic} nparts={nparts}'

    vbuf = bytearray(len(verts) * 48)
    for i, (pos, norm, uv, b0, b1, w0) in enumerate(verts):
        struct.pack_into(
            '<4fBBBB5fII', vbuf, i * 48,
            pos[0], pos[1], pos[2], w0,
            b0 & 0xFF, b1 & 0xFF, 0, 0,
            norm[0], norm[1], norm[2],
            uv[0], uv[1],
            0, 0,
        )

    flat_tris = []
    tg_entries = []
    for tex_idx, group_tris in body_tex_groups:
        start_idx = len(flat_tris) * 3
        flat_tris.extend(group_tris)
        tg_entries.append(struct.pack('<8I', len(group_tris), start_idx, 0, tex_idx, 0, 0, 0xFFFFFFFF, 0xFFFFFFFF))

    ibuf = bytearray(len(flat_tris) * 6)
    for i, (a, b, c) in enumerate(flat_tris):
        struct.pack_into('<3H', ibuf, i * 6, a, b, c)

    out = bytearray(align16(len(base_mdlb)))
    out[:len(base_mdlb)] = base_mdlb

    tg_file_off = len(out)
    for tg in tg_entries:
        out.extend(tg)

    vbh_file_off = len(out)
    out.extend(b'\x00' * 48)

    vb_file_off = align16(len(out))
    out.extend(b'\x00' * (vb_file_off - len(out)))
    out.extend(vbuf)

    ib_file_off = align16(len(out))
    out.extend(b'\x00' * (ib_file_off - len(out)))
    out.extend(ibuf)

    struct.pack_into(
        '<8I4f', out, vbh_file_off,
        vb_file_off - 16, len(verts), 0x1218, 48,
        ib_file_off - 16, len(flat_tris) * 3, 0, 0,
        0.0, 8.0, 0.0, 12.0,
    )

    po = 16 + 20 * 128
    struct.pack_into('<I', out, po + 0x00, vbh_file_off - 16)
    struct.pack_into('<I', out, po + 0x70, tg_file_off - 16)
    struct.pack_into('<I', out, po + 0x74, len(tg_entries))

    return bytes(out)


def build_spring_mdlb(base_mdlb: bytes, verts, tex_groups, bone_count: int) -> bytes:
    """Builds a standalone CLayeredProgress_MAYBE MDLB with `bone_count` bone nodes + 1 visual skinned mesh."""
    nparts = bone_count + 1
    # Copy material block from base_mdlb's part 20
    base_po = 16 + 20 * 128
    base_mat_off = struct.unpack_from('<I', base_mdlb, base_po + 4)[0] + 16
    mat_block = base_mdlb[base_mat_off : base_mat_off + 120]

    vbuf = bytearray(len(verts) * 48)
    for i, (pos, norm, uv, b0, b1, w0) in enumerate(verts):
        struct.pack_into(
            '<4fBBBB5fII', vbuf, i * 48,
            pos[0], pos[1], pos[2], w0,
            b0 & 0xFF, b1 & 0xFF, 0, 0,
            norm[0], norm[1], norm[2],
            uv[0], uv[1],
            0, 0,
        )

    flat_tris = []
    tg_entries = []
    for tex_idx, group_tris in tex_groups:
        start_idx = len(flat_tris) * 3
        flat_tris.extend(group_tris)
        tg_entries.append(struct.pack('<8I', len(group_tris), start_idx, 0, tex_idx, 0, 0, 0xFFFFFFFF, 0xFFFFFFFF))

    ibuf = bytearray(len(flat_tris) * 6)
    for i, (a, b, c) in enumerate(flat_tris):
        struct.pack_into('<3H', ibuf, i * 6, a, b, c)

    # Header (16 bytes) + nparts * 128-byte ProgressNodes
    hdr_end = 16 + nparts * 128
    out = bytearray(hdr_end)
    struct.pack_into('<4sIII', out, 0, b'MDLB', nparts, 0, 0)

    # Bone nodes 0..bone_count-1: linear chain 0->1->...->bone_count-1, with bone 0 sibling = visual part (bone_count)
    for p in range(bone_count):
        po = 16 + p * 128
        child_off = ((p + 1) * 128) if (p + 1 < bone_count) else 0
        sib_off = (bone_count * 128) if p == 0 else 0
        struct.pack_into('<4I', out, po + 0x00, 0, 0, p, 0xFFFFFFFF)
        struct.pack_into('<4f', out, po + 0x10, 0.0, 10.0, 0.0, 20.0)
        # nodeMatrix identity scale (1, 1, 1)
        struct.pack_into('<16f', out, po + 0x20, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 1, 0, 0, 0)
        struct.pack_into('<4I', out, po + 0x60, child_off, sib_off, 0, 6)

    # Append materials, triangle_groups, MeshDescription, vertex buffer, index buffer
    mat_file_off = align16(len(out))
    out.extend(b'\x00' * (mat_file_off - len(out)))
    out.extend(mat_block)

    tg_file_off = align16(len(out))
    out.extend(b'\x00' * (tg_file_off - len(out)))
    for tg in tg_entries:
        out.extend(tg)

    vbh_file_off = align16(len(out))
    out.extend(b'\x00' * (vbh_file_off - len(out)))
    out.extend(b'\x00' * 48)

    vb_file_off = align16(len(out))
    out.extend(b'\x00' * (vb_file_off - len(out)))
    out.extend(vbuf)

    ib_file_off = align16(len(out))
    out.extend(b'\x00' * (ib_file_off - len(out)))
    out.extend(ibuf)

    struct.pack_into(
        '<8I4f', out, vbh_file_off,
        vb_file_off - 16, len(verts), 0x1218, 48,
        ib_file_off - 16, len(flat_tris) * 3, 0, 0,
        0.0, 10.0, 0.0, 20.0,
    )

    # Visual mesh node (part index = bone_count)
    vpo = 16 + bone_count * 128
    struct.pack_into('<4I', out, vpo + 0x00, vbh_file_off - 16, mat_file_off - 16, bone_count, 0)
    struct.pack_into('<4f', out, vpo + 0x10, 0.0, 10.0, 0.0, 20.0)
    struct.pack_into('<8I', out, vpo + 0x60, 0, 0, 0, 6, tg_file_off - 16, len(tg_entries), 0, 0)

    return bytes(out)


def pack_springs_bin(built_springs) -> bytes:
    """Packs CustomSpringFile matching host/characters.h & CustomCharacters.hpp."""
    buf = bytearray()
    buf.extend(struct.pack('<3I', CUSTOM_SPRING_MAGIC, 1, len(built_springs)))
    bone_fmt = '<iI3f3f4f'  # 48 bytes per CustomSpringBone
    empty_bone = b'\x00' * struct.calcsize(bone_fmt)
    for g in range(CUSTOM_SPRING_MAX_GROUPS):
        if g < len(built_springs):
            bone_defs = built_springs[g][0]
            buf.extend(struct.pack('<I', len(bone_defs)))
            for j in range(CUSTOM_SPRING_MAX_BONES):
                if j < len(bone_defs):
                    lpar, pbody, bp, rdir, length, grav, damp, stiff = bone_defs[j]
                    buf.extend(struct.pack(
                        bone_fmt, lpar, pbody,
                        bp[0], bp[1], bp[2],
                        rdir[0], rdir[1], rdir[2],
                        length, grav, damp, stiff,
                    ))
                else:
                    buf.extend(empty_bone)
        else:
            buf.extend(struct.pack('<I', 0))
            buf.extend(empty_bone * CUSTOM_SPRING_MAX_BONES)
    return bytes(buf)


def extract_accent_color(tex_imgs: list[Image.Image], body_tex_groups) -> tuple[int, int, int]:
    """Picks a vibrant signature accent RGB color from the character's textures (weighted by
    sqrt(triangle_count) so high-poly monochrome shoes/skin do not drown out outfit/hair colors)."""
    import colorsys
    try:
        import numpy as _np
        bins = _np.zeros(24, dtype=_np.float64)
        bin_sin = _np.zeros(24, dtype=_np.float64)
        bin_cos = _np.zeros(24, dtype=_np.float64)
        bin_s = _np.zeros(24, dtype=_np.float64)
        bin_v = _np.zeros(24, dtype=_np.float64)
        for tex_idx, tris in body_tex_groups:
            if not tris or tex_idx >= len(tex_imgs):
                continue
            tw = math.sqrt(float(len(tris)))
            arr = _np.asarray(tex_imgs[tex_idx].convert('RGBA').resize((64, 64), Image.BILINEAR), dtype=_np.float32)
            a = arr[:, :, 3]
            r = arr[:, :, 0] / 255.0
            g = arr[:, :, 1] / 255.0
            b = arr[:, :, 2] / 255.0
            cmax = _np.maximum(_np.maximum(r, g), b)
            cmin = _np.minimum(_np.minimum(r, g), b)
            delta = cmax - cmin
            s = _np.where(cmax > 1e-4, delta / _np.maximum(cmax, 1e-4), 0.0)
            v = cmax
            mask = (a >= 128.0) & (v >= 0.22) & (s >= 0.22) & (delta > 1e-4)
            if not _np.any(mask):
                continue
            rm, gm, bm = r[mask], g[mask], b[mask]
            cm, dm, sm, vm = cmax[mask], delta[mask], s[mask], v[mask]
            h = _np.zeros_like(cm)
            is_r = (cm == rm)
            is_g = (~is_r) & (cm == gm)
            is_b = (~is_r) & (~is_g)
            h[is_r] = ((gm[is_r] - bm[is_r]) / dm[is_r]) % 6.0
            h[is_g] = ((bm[is_g] - rm[is_g]) / dm[is_g]) + 2.0
            h[is_b] = ((rm[is_b] - gm[is_b]) / dm[is_b]) + 4.0
            h_deg = (h * 60.0) % 360.0
            w = tw * (sm ** 2.0) * (vm ** 0.8)
            # Down-weight typical skin tones (peach/tan) so outfit, hair, and scarf accents win.
            skin = (h_deg >= 12.0) & (h_deg <= 42.0) & (sm < 0.62) & (vm > 0.52)
            w = _np.where(skin, w * 0.12, w)
            bi = _np.clip((h_deg / 15.0).astype(_np.int32), 0, 23)
            rad = h_deg * (math.pi / 180.0)
            _np.add.at(bins, bi, w)
            _np.add.at(bin_sin, bi, w * _np.sin(rad))
            _np.add.at(bin_cos, bi, w * _np.cos(rad))
            _np.add.at(bin_s, bi, w * sm)
            _np.add.at(bin_v, bi, w * vm)
        if float(bins.sum()) > 1e-3:
            # Smooth neighboring bins slightly so split hues don't lose to narrower peaks
            smooth = bins + 0.25 * _np.roll(bins, 1) + 0.25 * _np.roll(bins, -1)
            best = int(_np.argmax(smooth))
            tot = float(bins[best])
            if tot > 1e-6:
                hue = (math.atan2(float(bin_sin[best]), float(bin_cos[best])) / (2.0 * math.pi)) % 1.0
                sat = max(0.78, min(0.98, float(bin_s[best] / tot) * 1.15))
                val = max(0.88, min(0.98, float(bin_v[best] / tot) * 1.15))
                rr, gg, bb = colorsys.hsv_to_rgb(hue, sat, val)
                return (int(round(rr * 255)), int(round(gg * 255)), int(round(bb * 255)))
    except Exception:
        pass
    return (102, 204, 255)


def parse_hex_color(raw: str) -> tuple[int, int, int]:
    s = raw.strip().lstrip('#')
    if s.lower().startswith('0x'):
        s = s[2:]
    if len(s) != 6:
        raise ValueError(f'Invalid --trail-color {raw!r} (expected #RRGGBB)')
    return (int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16))


_GRAYSCALE_TRAIL_SWIZZLED: bytes | None = None


def encode_trail_texture_record(tex_key: int) -> bytes:
    """Encodes a 32x32 neutral-white additive-glow skate ribbon TextureRecord matching vanilla
    JSRF Section 9 falloff (tinted at runtime by character.ini / outfit.ini trail_color)."""
    global _GRAYSCALE_TRAIL_SWIZZLED
    if _GRAYSCALE_TRAIL_SWIZZLED is None:
        size = 32
        raw = bytearray(size * size * 4)
        for y in range(size):
            # Soft profile across ribbon width with a bold bright core (matches Beat.dat / Gum.dat)
            vn = (y + 0.5) / size
            vy = max(0.0, math.sin(vn * math.pi)) ** 0.85
            for x in range(size):
                # Bright at skate (x=0), smooth fade to black by tail (x=28..31)
                un = x / (size - 1.0)
                ux = max(0.0, 1.0 - (un / 0.90)) ** 1.25 if un < 0.90 else 0.0
                # Peak ~235 gives vivid additive SRCALPHA+ONE glow when tinted by trail_color
                lum = int(round(235.0 * ux * vy))
                i = (y * size + x) * 4
                raw[i] = lum
                raw[i + 1] = lum
                raw[i + 2] = lum
                raw[i + 3] = 255
        _GRAYSCALE_TRAIL_SWIZZLED = swizzle_bgra(bytes(raw), size)
    hdr = struct.pack('<8I', tex_key, 0, 0, 0, 0, 32, 0x00000006, 1)
    return hdr + _GRAYSCALE_TRAIL_SWIZZLED


def build_character_dat(base_dat: bytes, verts, tex_imgs, body_tex_groups, built_springs, char_name: str, swizzled_cache: dict | None = None) -> bytes:
    sections = unpack_file_section(base_dat)
    assert len(sections) == 10, f'Expected 10 sections in base .dat, got {len(sections)}'

    base_hash = struct.unpack('<I', hashlib.md5(char_name.encode()).digest()[:4])[0] & 0x0FFFFFF0
    tex_keys = [0x60000000 | ((base_hash + i) & 0x0FFFFFFF) for i in range(len(tex_imgs))]
    part_tex_block = struct.pack(f'<I{len(tex_keys)}I', len(tex_keys), *tex_keys)

    # Section 0: partTextures for section 1's 13 models
    sec0 = unpack_file_section(sections[0])
    sections[0] = pack_file_section([part_tex_block if entry else b'' for entry in sec0])

    # Section 1: 13 models (normal, expressions, grind/boost/trick/LOD)
    sec1 = unpack_file_section(sections[1])
    base_mdlb = sec1[0]
    patched_mdlb = patch_mdlb_part20(base_mdlb, verts, body_tex_groups)
    for idx in range(len(sec1)):
        if sec1[idx]:
            sec1[idx] = patched_mdlb
    sections[1] = pack_file_section(sec1)

    # Section 2 & 3: clear base character's trick/boost ghost
    sections[2] = pack_file_section([b''])
    sections[3] = pack_file_section([b''])

    # Section 6 & 7: secondary spring-bone models (or empty if none, hiding base skates)
    sec6_entries = [b''] * 10
    sec7_entries = [b''] * 10
    for g_idx, (bone_defs, local_verts, local_tex_groups) in enumerate(built_springs[:10]):
        sec6_entries[g_idx] = part_tex_block
        sec7_entries[g_idx] = patch_mdlb_part20(base_mdlb, local_verts, local_tex_groups)
    sections[6] = pack_file_section(sec6_entries)
    sections[7] = pack_file_section(sec7_entries)

    # Section 8: textures
    tex_records = [encode_texture_record(img, key, size=512, swizzled_cache=swizzled_cache) for img, key in zip(tex_imgs, tex_keys)]
    sections[8] = pack_file_section(tex_records)

    # Section 9: neutral-white additive skate ribbon glow (tinted via character.ini / outfit.ini trail_color)
    trail_key = 0x68000000 | (base_hash & 0x0FFFFFFF)
    sections[9] = pack_file_section([encode_trail_texture_record(trail_key)])

    return pack_file_section(sections)


# ---- BRC AudioClip extraction & JSRF 26-slot NORM sound bank packing -----------------------

VOICE_CATEGORIES = (
    'VoiceJump',
    'VoiceCombo',
    'VoiceBoostTrick',
    'VoiceTalk',
    'VoiceGetHit',
    'VoiceDie',
    'VoiceDieFall',
)

JSRF_SAMPLE_RATE = 22050


def build_canonical_wav(samples_i16: array.array, sample_rate: int = JSRF_SAMPLE_RATE) -> bytes:
    """Builds a minimal canonical RIFF WAVE (fmt size=16, PCM mono 16-bit, data immediately after)
    so WavInfo::WavInfo's fixed-offset parser reads it without extra chunks."""
    pcm = samples_i16.tobytes()
    data_size = len(pcm)
    riff_size = 36 + data_size
    header = struct.pack(
        '<4sI4s4sIHHIIHH4sI',
        b'RIFF', riff_size, b'WAVE',
        b'fmt ', 16, 1, 1, sample_rate, sample_rate * 2, 2, 16,
        b'data', data_size,
    )
    return header + pcm


def make_silent_wav(duration_s: float = 0.03) -> bytes:
    n = max(1, int(JSRF_SAMPLE_RATE * duration_s))
    return build_canonical_wav(array.array('h', [0] * n))


def normalize_wav_to_jsrf_pcm(wav_bytes: bytes) -> tuple[bytes, float]:
    """Decodes an arbitrary PCM WAV to 22050 Hz 16-bit mono canonical PCM, trims silence,
    and peak-normalizes. Returns (canonical_wav_bytes, duration_seconds)."""
    with wave.open(io.BytesIO(wav_bytes), 'rb') as wf:
        nch = wf.getnchannels()
        sampwidth = wf.getsampwidth()
        framerate = wf.getframerate()
        nframes = wf.getnframes()
        raw = wf.readframes(nframes)

    if nframes == 0 or framerate <= 0:
        return make_silent_wav(), 0.0

    # Decode to float samples in [-1.0, 1.0], downmixing to mono
    if sampwidth == 2:
        vals = array.array('h')
        vals.frombytes(raw)
        if sys.byteorder != 'little':
            vals.byteswap()
        if nch == 1:
            mono = [v / 32768.0 for v in vals]
        else:
            inv = 1.0 / (32768.0 * nch)
            mono = [sum(vals[i + c] for c in range(nch)) * inv for i in range(0, len(vals) - nch + 1, nch)]
    elif sampwidth == 1:
        if nch == 1:
            mono = [(b - 128) / 128.0 for b in raw]
        else:
            inv = 1.0 / (128.0 * nch)
            mono = [sum(raw[i + c] - 128 for c in range(nch)) * inv for i in range(0, len(raw) - nch + 1, nch)]
    elif sampwidth == 3:
        stride = 3 * nch
        inv = 1.0 / (8388608.0 * nch)
        mono = []
        for off in range(0, len(raw) - stride + 1, stride):
            acc = 0
            for c in range(nch):
                o = off + c * 3
                s = raw[o] | (raw[o + 1] << 8) | (raw[o + 2] << 16)
                if s & 0x800000:
                    s -= 0x1000000
                acc += s
            mono.append(acc * inv)
    elif sampwidth == 4:
        vals = array.array('i')
        vals.frombytes(raw)
        if sys.byteorder != 'little':
            vals.byteswap()
        inv = 1.0 / (2147483648.0 * nch)
        mono = [sum(vals[i + c] for c in range(nch)) * inv for i in range(0, len(vals) - nch + 1, nch)]
    else:
        return make_silent_wav(), 0.0

    if not mono:
        return make_silent_wav(), 0.0

    # Linear resample to 22050 Hz
    if framerate != JSRF_SAMPLE_RATE:
        ratio = framerate / float(JSRF_SAMPLE_RATE)
        out_len = max(1, int(round(len(mono) / ratio)))
        src_last = len(mono) - 1
        resampled = [0.0] * out_len
        for i in range(out_len):
            pos = i * ratio
            idx = int(pos)
            if idx >= src_last:
                resampled[i] = mono[src_last]
            else:
                frac = pos - idx
                resampled[i] = mono[idx] + (mono[idx + 1] - mono[idx]) * frac
        mono = resampled

    # Trim leading/trailing silence below -46 dB (~0.005), keeping 10 ms pad
    thresh = 0.005
    pad = int(JSRF_SAMPLE_RATE * 0.01)
    first = 0
    last = len(mono) - 1
    while first < last and abs(mono[first]) < thresh:
        first += 1
    while last > first and abs(mono[last]) < thresh:
        last -= 1
    if abs(mono[first]) >= thresh:
        mono = mono[max(0, first - pad) : min(len(mono), last + pad + 1)]
    else:
        return make_silent_wav(), 0.0

    # Cap extreme clip lengths (> 4.0s) so huge music/voice clips do not bloat sounds.dat
    max_samples = JSRF_SAMPLE_RATE * 4
    if len(mono) > max_samples:
        mono = mono[:max_samples]

    # Peak-normalize to ~-1.5 dBFS (27500 / 32768)
    peak = max((abs(s) for s in mono), default=0.0)
    gain = (27500.0 / peak) if peak > 1e-4 else 0.0
    out_i16 = array.array('h', (max(-32767, min(32767, int(round(s * gain)))) for s in mono))
    return build_canonical_wav(out_i16, JSRF_SAMPLE_RATE), len(out_i16) / float(JSRF_SAMPLE_RATE)


def unpack_norm_sound_bank(data: bytes) -> list[bytes]:
    """Unpacks a vanilla JSRF NORM pv_*.dat sound bank into its list of raw WAV entries."""
    magic, cnt = struct.unpack_from('<4sI', data, 0)
    if magic != b'NORM':
        sys.exit(f'Expected NORM sound bank, got {magic!r}')
    entries = []
    off = 0x10
    for _ in range(cnt):
        e_off, e_nxt, e_sz, _ = struct.unpack_from('<4I', data, off)
        entries.append(data[e_off : e_off + e_sz] if e_sz else b'')
        if e_nxt == 0:
            break
        off = e_nxt
    return entries


def pack_norm_sound_bank(wav_entries: list[bytes]) -> bytes:
    """Packs 26 WAV blobs into JSRF's interleaved NORM FileSection format (pv_*.dat)."""
    cnt = len(wav_entries)
    cur = 0x10
    layout = []
    for i, wav in enumerate(wav_entries):
        e_off = cur + 16
        next_cur = align16(e_off + len(wav))
        layout.append((cur, e_off, next_cur if i + 1 < cnt else 0, wav))
        cur = next_cur
    # Append 16 trailing zero bytes so WavInfo::WavInfo's post-data 'smpl' check never reads past EOF
    out = bytearray(cur + 16)
    struct.pack_into('<4sIII', out, 0, b'NORM', cnt, 0, 0)
    for hdr_off, e_off, e_nxt, wav in layout:
        struct.pack_into('<4I', out, hdr_off, e_off, e_nxt, len(wav), 0)
        out[e_off : e_off + len(wav)] = wav
    return bytes(out)


def extract_cbb_sounds(cbb_bytes: bytes, base_sounds_path: Path | None = None, env=None) -> tuple[bytes, int] | None:
    """Extracts voice AudioClips from a CrewBoom .cbb and packs a 26-slot JSRF sounds.dat.
    Returns (sounds_dat_bytes, unique_clips_used) or None if the .cbb has no voice clips."""
    if env is None:
        env = UnityPy.load(cbb_bytes)

    audio_by_id = {}
    for obj in env.objects:
        if obj.type.name == 'AudioClip':
            audio_by_id[obj.path_id] = obj
    if not audio_by_id:
        return None

    cat_pids: dict[str, list[int]] = {k: [] for k in VOICE_CATEGORIES}
    found_def = False
    for obj in env.objects:
        if obj.type.name == 'MonoBehaviour':
            try:
                tree = obj.read_typetree()
            except Exception:
                continue
            if any(k in tree for k in VOICE_CATEGORIES):
                found_def = True
                for k in VOICE_CATEGORIES:
                    seen = set()
                    for entry in tree.get(k, []) or []:
                        pid = entry.get('m_PathID', 0) if isinstance(entry, dict) else 0
                        if pid and pid in audio_by_id and pid not in seen:
                            seen.add(pid)
                            cat_pids[k].append(pid)
                break

    # Fallback: if no CharacterDefinition MonoBehaviour had voice arrays, match AudioClip names
    if not found_def or not any(cat_pids.values()):
        for pid, obj in sorted(audio_by_id.items()):
            name = getattr(obj.read(), 'm_Name', '').lower()
            if 'jump' in name:
                cat_pids['VoiceJump'].append(pid)
            elif 'boost' in name:
                cat_pids['VoiceBoostTrick'].append(pid)
            elif 'combo' in name:
                cat_pids['VoiceCombo'].append(pid)
            elif 'talk' in name:
                cat_pids['VoiceTalk'].append(pid)
            elif 'fall' in name:
                cat_pids['VoiceDieFall'].append(pid)
            elif 'die' in name or 'death' in name:
                cat_pids['VoiceDie'].append(pid)
            elif 'hit' in name or 'hurt' in name or 'damage' in name:
                cat_pids['VoiceGetHit'].append(pid)

    if not any(cat_pids.values()):
        return None

    # Decode and normalize clips on demand, caching by path_id.
    decoded_cache: dict[int, tuple[bytes, float] | None] = {}

    def get_decoded(pid: int) -> tuple[bytes, float] | None:
        if pid in decoded_cache:
            return decoded_cache[pid]
        try:
            ac = audio_by_id[pid].read()
            samples = ac.samples
            if not samples:
                decoded_cache[pid] = None
                return None
            raw_wav = next(iter(samples.values()))
            res = normalize_wav_to_jsrf_pcm(raw_wav)
            decoded_cache[pid] = res if res[1] > 0.0 else None
        except Exception:
            decoded_cache[pid] = None
        return decoded_cache[pid]

    def select_pool(cats: list[str], count: int, used_pids: set[int]) -> list[int]:
        """Deterministically selects up to `count` clip path_ids from the first non-empty
        category chain, preferring 0.2s-1.8s durations and spreading across large pools."""
        pool = []
        seen = set()
        for c in cats:
            for pid in sorted(cat_pids.get(c, [])):
                if pid not in seen:
                    seen.add(pid)
                    pool.append(pid)
            if pool:
                break
        if not pool:
            return []
        # For very large pools (400+ clips), sample at most 32 evenly spaced candidates before decoding
        if len(pool) > 32:
            step = len(pool) / 32.0
            pool = [pool[int(i * step)] for i in range(32)]
        valid = []
        for pid in pool:
            dec = get_decoded(pid)
            if dec is not None:
                dur = dec[1]
                ideal = 0 if (0.2 <= dur <= 1.8) else 1
                valid.append((ideal, pid))
        if not valid:
            return []
        ideal_only = [pid for ideal, pid in valid if ideal == 0]
        candidates = ideal_only if len(ideal_only) >= min(count, len(valid)) else [pid for _, pid in valid]
        # Prefer clips not already assigned to earlier slots if enough exist
        fresh = [pid for pid in candidates if pid not in used_pids]
        pick_from = fresh if len(fresh) >= count else candidates
        picked = []
        for i in range(count):
            idx = int(i * len(pick_from) / max(count, 1)) % len(pick_from)
            pid = pick_from[idx]
            picked.append(pid)
            used_pids.add(pid)
        return picked

    # Load optional --base-sounds entries for unused/cutscene slots
    base_entries = unpack_norm_sound_bank(base_sounds_path.read_bytes()) if base_sounds_path and base_sounds_path.exists() else None
    silent_wav = make_silent_wav()

    # Collect any valid fallback clip from all categories
    all_cats = list(VOICE_CATEGORIES)
    used_pids: set[int] = set()
    slots: list[bytes | None] = [None] * 26

    def assign(slot_indices: list[int], cat_chain: list[list[str]]):
        picked: list[int] = []
        for cats in cat_chain:
            picked = select_pool(cats, len(slot_indices), used_pids)
            if picked:
                break
        if not picked:
            picked = select_pool(all_cats, len(slot_indices), used_pids)
        if not picked:
            return
        for i, slot in enumerate(slot_indices):
            pid = picked[i % len(picked)]
            dec = get_decoded(pid)
            if dec is not None:
                slots[slot] = dec[0]

    # Map BRC voice categories to JSRF's 26 voice slots
    assign([1, 2, 3],           [['VoiceJump'], ['VoiceCombo'], ['VoiceBoostTrick']])
    assign([4, 5, 6],           [['VoiceCombo', 'VoiceBoostTrick'], ['VoiceJump']])
    assign([7],                 [['VoiceBoostTrick'], ['VoiceCombo'], ['VoiceGetHit']])
    assign([8],                 [['VoiceCombo'], ['VoiceTalk']])
    assign([9],                 [['VoiceTalk'], ['VoiceBoostTrick'], ['VoiceCombo']])
    assign([11],                [['VoiceDie'], ['VoiceDieFall'], ['VoiceGetHit']])
    assign([12],                [['VoiceJump'], ['VoiceBoostTrick']])
    assign([14, 18, 19, 20, 21], [['VoiceGetHit'], ['VoiceDie']])
    assign([22],                [['VoiceDieFall'], ['VoiceGetHit'], ['VoiceDie']])
    assign([24, 25],            [['VoiceTalk'], ['VoiceCombo']])

    # Cutscene / unused PlayPlayerCue slots: copy from --base-sounds if provided, else VoiceTalk/VoiceCombo or silence
    for slot in (0, 10, 13, 15, 16, 17, 23):
        if base_entries and slot < len(base_entries) and base_entries[slot]:
            slots[slot] = base_entries[slot]
        else:
            picked = select_pool(['VoiceTalk', 'VoiceCombo'], 1, set())
            if picked:
                dec = get_decoded(picked[0])
                slots[slot] = dec[0] if dec else silent_wav
            else:
                slots[slot] = silent_wav

    final_slots = [s if s is not None else silent_wav for s in slots]
    return pack_norm_sound_bank(final_slots), len(used_pids)


def convert_cbb_bytes(
    cbb_bytes: bytes,
    out_dir: Path,
    base_dat: bytes,
    base_char: str,
    name: str,
    outfit: int = 0,
    all_outfits: bool = False,
    no_sounds: bool = False,
    no_springs: bool = False,
    base_sounds: Path | None = None,
    trail_color: tuple[int, int, int] | None = None,
) -> str:
    dst_bone_pos = read_jsrf_bone_positions(base_dat)
    ctx = load_cbb_context(cbb_bytes)
    all_list = list_cbb_outfits(cbb_bytes, env=ctx['env'])
    outfits = all_list if all_outfits else [(outfit, all_list[min(outfit, len(all_list) - 1)][1])]

    out_dir.mkdir(parents=True, exist_ok=True)
    outfits_dir = out_dir / 'outfits'
    if all_outfits and outfits_dir.is_dir():
        import shutil
        shutil.rmtree(outfits_dir)

    portrait_saved = False
    outfit0_name = outfits[0][1]
    y_offset0 = 0.0
    char_scale0 = 1.0
    trail_rgb0 = (102, 204, 255)
    written_outfits = 0
    head_bone_y = dst_bone_pos[11][1] if dst_bone_pos and 11 in dst_bone_pos else 16.26
    for pos_idx, (oi, oname) in enumerate(outfits):
        try:
            verts, tex_imgs, body_tex_groups, built_springs, portrait_img = extract_cbb(
                cbb_bytes, dst_bone_pos=dst_bone_pos, outfit_idx=oi, enable_springs=not no_springs, ctx=ctx,
            )
        except SystemExit as e:
            if pos_idx > 0:
                continue
            raise
        out_dat = build_character_dat(base_dat, verts, tex_imgs, body_tex_groups, built_springs, f'{name}:{oi}', swizzled_cache=ctx['swizzled_cache'])
        outfit_rgb = trail_color if trail_color is not None else extract_accent_color(tex_imgs, body_tex_groups)
        foot_ys = [v[0][1] for v in verts if v[3] in (4, 7)]
        y_min = min(foot_ys) if foot_ys else min((v[0][1] for v in verts), default=0.0)
        y_max = max((v[0][1] for v in verts), default=17.0)
        if pos_idx == 0:
            height = max(y_max - y_min, 1.0)
            above_head = y_max - head_bone_y
            if above_head > 8.0:
                char_scale0 = max(0.50, min(0.80, 14.5 / height))
            elif height > 19.5:
                char_scale0 = max(0.75, min(0.95, 18.0 / height))
            else:
                char_scale0 = 1.0
        # PlayerHelpers applies SetTranslateTransformed(0, y_offset, 0) BEFORE Scale(cs, cs, cs),
        # so world foot Y is y_offset + y_min * char_scale0.
        y_offset = max(-4.5, min(2.0, -y_min * char_scale0)) if abs(y_min * char_scale0) > 0.15 else 0.0

        if pos_idx == 0:
            y_offset0 = y_offset
            trail_rgb0 = outfit_rgb
            (out_dir / 'model.dat').write_bytes(out_dat)
            if built_springs:
                (out_dir / 'springs.bin').write_bytes(pack_springs_bin(built_springs))
            else:
                (out_dir / 'springs.bin').unlink(missing_ok=True)
            if portrait_img is not None and not portrait_saved:
                portrait_img.convert('RGBA').save(out_dir / 'portrait.png')
                portrait_saved = True
        else:
            import re as _re
            oslug = _re.sub(r'[^a-z0-9]+', '-', oname.lower()).strip('-') or f'outfit-{pos_idx}'
            odir = outfits_dir / f'{pos_idx:02d}-{oslug}'
            odir.mkdir(parents=True, exist_ok=True)
            (odir / 'model.dat').write_bytes(out_dat)
            if built_springs:
                (odir / 'springs.bin').write_bytes(pack_springs_bin(built_springs))
            oini = [f'name = {oname}', f'trail_color = #{outfit_rgb[0]:02X}{outfit_rgb[1]:02X}{outfit_rgb[2]:02X}']
            if abs(y_offset) > 0.05:
                oini.append(f'y_offset = {y_offset:.2f}')
            (odir / 'outfit.ini').write_text('\n'.join(oini) + '\n')
        written_outfits += 1

    sounds_msg = ''
    if not no_sounds:
        sounds_res = extract_cbb_sounds(cbb_bytes, base_sounds, env=ctx['env'])
        if sounds_res is not None:
            sounds_dat, clip_count = sounds_res
            (out_dir / 'sounds.dat').write_bytes(sounds_dat)
            sounds_msg = f', {clip_count} clips'
        else:
            (out_dir / 'sounds.dat').unlink(missing_ok=True)

    ini_lines = [f'name = {name}', f'base = {base_char}']
    if written_outfits > 1:
        ini_lines.append(f'outfit_name = {outfit0_name}')
    ini_lines.append(f'trail_color = #{trail_rgb0[0]:02X}{trail_rgb0[1]:02X}{trail_rgb0[2]:02X}')
    if abs(char_scale0 - 1.0) > 0.02:
        ini_lines.append(f'scale = {char_scale0:.2f}')
    if abs(y_offset0) > 0.05:
        ini_lines.append(f'y_offset = {y_offset0:.2f}')
    (out_dir / 'character.ini').write_text('\n'.join(ini_lines) + '\n')
    return f'{name}: {written_outfits} outfit(s), trail=#{trail_rgb0[0]:02X}{trail_rgb0[1]:02X}{trail_rgb0[2]:02X}{sounds_msg}'


def _batch_worker(task):
    cbb_path, out_dir, base_dat_path, base_char, name, all_outfits, no_sounds, no_springs, base_sounds, trail_color = task
    try:
        cbb_bytes, _ = load_cbb_bytes(cbb_path)
        msg = convert_cbb_bytes(
            cbb_bytes, out_dir, base_dat_path.read_bytes(), base_char, name,
            outfit=0, all_outfits=all_outfits, no_sounds=no_sounds, no_springs=no_springs,
            base_sounds=base_sounds, trail_color=trail_color,
        )
        return True, msg
    except Exception as e:
        return False, f'{name}: {e}'


def main():
    ap = argparse.ArgumentParser(description='Convert BRC CrewBoom (.cbb/.zip) character mod(s) to Jet2 custom character(s).')
    ap.add_argument('input', type=Path, help='Path to .cbb, .zip, or directory of .cbb files (with --batch)')
    ap.add_argument('output', type=Path, help='Output character folder (or custom/characters root with --batch)')
    ap.add_argument('--base-dat', type=Path, required=True, help='Path to vanilla base character .dat (e.g. Gum.dat)')
    ap.add_argument('--base-char', default='Gum', help='Base character name for character.ini (default: Gum)')
    ap.add_argument('--name', help='Display name for character.ini (default: .cbb filename)')
    ap.add_argument('--no-sounds', action='store_true', help='Skip extracting voice AudioClips into sounds.dat')
    ap.add_argument('--no-springs', action='store_true', help='Skip secondary spring-bone extraction')
    ap.add_argument('--outfit', type=int, default=0, help='CrewBoom outfit index to export (default: 0)')
    ap.add_argument('--all-outfits', action='store_true', help='Export all CrewBoom outfits (outfit 0 at root, 1+ in outfits/)')
    ap.add_argument('--base-sounds', type=Path, help='Optional vanilla pv_*.dat used for cutscene/unused slots')
    ap.add_argument('--trail-color', help='Optional explicit skate trail hex color (e.g. #FF3366); default auto-extracts accent color')
    ap.add_argument('--batch', action='store_true', help='Convert all .cbb files under input directory in parallel')
    ap.add_argument('-j', '--jobs', type=int, default=min(16, os.cpu_count() or 4), help='Parallel worker processes for --batch')
    args = ap.parse_args()

    explicit_trail = parse_hex_color(args.trail_color) if args.trail_color else None

    if args.batch:
        import re as _re, time
        from concurrent.futures import ProcessPoolExecutor
        t0 = time.monotonic()
        cbbs = sorted(args.input.rglob('*.cbb')) if args.input.is_dir() else [args.input]
        tasks = []
        for cbb in cbbs:
            raw_name = cbb.stem.replace('_', ' ').strip()
            slug = _re.sub(r'[^a-z0-9]+', '-', raw_name.lower()).strip('-') or 'brc-char'
            tasks.append((cbb, args.output / slug, args.base_dat, args.base_char, raw_name,
                          args.all_outfits, args.no_sounds, args.no_springs, args.base_sounds, explicit_trail))
        with ProcessPoolExecutor(max_workers=max(1, args.jobs)) as pool:
            results = list(pool.map(_batch_worker, tasks))
        ok = sum(1 for r in results if r[0])
        for success, msg in results:
            if not success:
                print(f'  ! {msg}')
        print(f'Batch converted {ok}/{len(tasks)} characters in {time.monotonic() - t0:.1f}s ({args.jobs} workers)')
        return

    base_dat = args.base_dat.read_bytes()
    cbb_bytes, stem = load_cbb_bytes(args.input)
    name = args.name or stem
    msg = convert_cbb_bytes(
        cbb_bytes, args.output, base_dat, args.base_char, name,
        outfit=args.outfit, all_outfits=args.all_outfits,
        no_sounds=args.no_sounds, no_springs=args.no_springs,
        base_sounds=args.base_sounds, trail_color=explicit_trail,
    )
    print(f'Wrote {args.output} ({msg})')


if __name__ == '__main__':
    main()
