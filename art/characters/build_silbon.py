# Builds El Silbón, the chapter 1 boss of Nightmare 58: a starved 3.4 m giant of the Venezuelan
# Llanos with arms down to his knees, a battered wide-brimmed sombrero llanero, emaciated gaunt
# face with articulated jaw and glowing phase-shifting eyes, tattered linen shirt exposing ribs
# and spine, a lethal right razor-claw, and the heavy burlap sack of his father's bones in his
# left hand.
#
# Style: low-poly flat-shaded, color-by-material (docs/art_guide.md), ~8k tris.
# Rig & Godot compatibility: preserves EVERY bone name, hierarchy, and joint position expected
# by animate_silbon.py, silbon_enemy.tscn, and silbon_enemy.cpp (including mesh "silbon",
# armature "armature_silbon", and eye emission material "eye_glow").
# Faces -Y with feet grounded at z = 0, in A-pose. +X is the character's left.
#   blender --background --python art/characters/build_silbon.py
# Writes art/characters/silbon.blend rigged and without animations; animate_silbon.py adds clips
# and exports game/models/characters/silbon.glb.
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "props"))

from beast_tools import Tags, mirrored, rig  # noqa: E402
from char_kit import audit_scene, make_material, ring, solid_shell  # noqa: E402
from prop_tools import Shape, material  # noqa: E402

BLEND_PATH = os.path.join(HERE, "silbon.blend")

# Exact skeleton joint anchors — DO NOT alter (animate_silbon.py & silbon_enemy.tscn depend on them).
SHOULDER = (0.36, 0.0, 2.58)
ELBOW = (0.62, 0.0, 1.95)
WRIST = (0.86, -0.03, 1.3)
HAND_END = (0.93, -0.03, 1.16)
FINGER_END = (1.02, -0.03, 0.98)
THUMB_END = (0.88, -0.15, 1.17)
HIP = (0.14, 0.0, 1.75)
KNEE = (0.16, -0.02, 0.95)
ANKLE = (0.17, 0.02, 0.14)
BALL = (0.17, -0.13, 0.05)
TOE = (0.17, -0.3, 0.04)
# Where the left fist holds the neck of the sack; the sack hangs straight down from it.
GRIP = (0.95, -0.03, 1.12)


def flip(point):
  return (-point[0], point[1], point[2])


def bones():
  """Bones as name: (head, tail, parent), for the side +X; _l bones get a mirrored _r twin."""
  return mirrored({
    # Carries root motion, so it sits on the ground and has no vertex weights.
    "root": ((0, 0, 0), (0, 0.2, 0), None),
    "hips": ((0, 0, 1.75), (0, 0, 1.95), "root"),
    "spine": ((0, 0.02, 1.95), (0, 0.02, 2.25), "hips"),
    "chest": ((0, 0.02, 2.25), (0, 0.02, 2.6), "spine"),
    "neck": ((0, 0.04, 2.62), (0, 0.04, 2.85), "chest"),
    "head": ((0, 0.04, 2.85), (0, 0.04, 3.25), "neck"),
    "jaw": ((0, -0.04, 2.95), (0, -0.16, 2.8), "head"),
    "shoulder_l": ((0.08, 0, 2.6), SHOULDER, "chest"),
    "upper_arm_l": (SHOULDER, ELBOW, "shoulder_l"),
    "lower_arm_l": (ELBOW, WRIST, "upper_arm_l"),
    "hand_l": (WRIST, HAND_END, "lower_arm_l"),
    "fingers_l": (HAND_END, FINGER_END, "hand_l"),
    "thumb_l": (WRIST, THUMB_END, "hand_l"),
    "upper_leg_l": (HIP, KNEE, "hips"),
    "lower_leg_l": (KNEE, ANKLE, "upper_leg_l"),
    "foot_l": (ANKLE, BALL, "lower_leg_l"),
    "toes_l": (BALL, TOE, "foot_l"),
    # Points from the neck of the sack to its bottom. The clips swing it like a flail.
    "sack": (GRIP, (GRIP[0], GRIP[1], GRIP[2] - 0.3), "hand_l"),
  })


def reset():
  # Factory settings would also unload the add-ons of a Blender that is open, so only clear data.
  if bpy.app.background:
    bpy.ops.wm.read_factory_settings(use_empty=True)
    return
  for data in (bpy.data.objects, bpy.data.meshes, bpy.data.armatures, bpy.data.materials, bpy.data.actions):
    for item in list(data):
      data.remove(item)


def make_materials():
  # Eye material keeps Base Color near black so silbon_enemy.cpp phase emission tints stay pure.
  eye = material("eye_glow", (0.85, 0.90, 1.0), roughness=0.20, glow=3.2)
  bsdf = eye.node_tree.nodes.get("Principled BSDF")
  if bsdf is not None:
    bsdf.inputs["Base Color"].default_value = (0.02, 0.02, 0.03, 1.0)

  return {
    "skin_pale": make_material("skin_pale", (0.48, 0.51, 0.44), roughness=0.86),
    "skin_mid": make_material("skin_mid", (0.35, 0.38, 0.32), roughness=0.88),
    "skin_dark": make_material("skin_dark", (0.20, 0.22, 0.19), roughness=0.90),
    "lip_dark": make_material("lip_dark", (0.25, 0.22, 0.21), roughness=0.84),
    "socket": make_material("socket", (0.018, 0.018, 0.022), roughness=0.96),
    "gums": make_material("gums", (0.24, 0.07, 0.07), roughness=0.70),
    "eye_glow": eye,
    "hair_dark": make_material("hair_dark", (0.08, 0.075, 0.068), roughness=0.90),
    "bone_light": make_material("bone_light", (0.87, 0.80, 0.64), roughness=0.78),
    "bone_mid": make_material("bone_mid", (0.68, 0.60, 0.45), roughness=0.82),
    "bone_dark": make_material("bone_dark", (0.42, 0.35, 0.25), roughness=0.86),
    "teeth_old": make_material("teeth_old", (0.76, 0.69, 0.49), roughness=0.62),
    "cavity": make_material("cavity", (0.085, 0.038, 0.042), roughness=0.94),
    "claw": make_material("claw", (0.12, 0.095, 0.085), roughness=0.40),
    "blood": make_material("blood", (0.28, 0.048, 0.040), roughness=0.46),
    "straw_light": make_material("straw_light", (0.64, 0.50, 0.24), roughness=0.88),
    "straw_mid": make_material("straw_mid", (0.48, 0.36, 0.17), roughness=0.90),
    "straw_dark": make_material("straw_dark", (0.29, 0.21, 0.095), roughness=0.93),
    "hat_band": make_material("hat_band", (0.14, 0.09, 0.06), roughness=0.84),
    "scarf_red": make_material("scarf_red", (0.46, 0.095, 0.078), roughness=0.86),
    "scarf_dark": make_material("scarf_dark", (0.23, 0.045, 0.038), roughness=0.88),
    # Weathered, sweat-yellowed dusty linen so pale ribs & crimson scarf pop strongly
    "shirt_light": make_material("shirt_light", (0.58, 0.53, 0.43), roughness=0.89),
    "shirt_mid": make_material("shirt_mid", (0.43, 0.39, 0.31), roughness=0.91),
    "shirt_grime": make_material("shirt_grime", (0.25, 0.22, 0.17), roughness=0.93),
    "button": make_material("button", (0.22, 0.16, 0.10), roughness=0.70),
    "pants_mid": make_material("pants_mid", (0.21, 0.19, 0.16), roughness=0.89),
    "pants_dark": make_material("pants_dark", (0.12, 0.11, 0.095), roughness=0.92),
    "belt": make_material("belt", (0.20, 0.12, 0.075), roughness=0.78),
    "buckle": make_material("buckle", (0.60, 0.46, 0.21), roughness=0.35, metallic=0.75),
    "burlap_light": make_material("burlap_light", (0.47, 0.36, 0.22), roughness=0.92),
    "burlap_mid": make_material("burlap_mid", (0.35, 0.26, 0.155), roughness=0.94),
    "burlap_dark": make_material("burlap_dark", (0.21, 0.155, 0.092), roughness=0.95),
    "rope": make_material("rope", (0.58, 0.48, 0.29), roughness=0.92),
  }


# --- Helpers ---------------------------------------------------------------------------------
def add_long_bone(shape, a, b, radius, knob_a, knob_b, mat_shaft, mat_ends, n=6):
  """Faceted bone shaft with twin-condyle style flared ends."""
  a, b = Vector(a), Vector(b)
  axis = (b - a).normalized()
  ref = Vector((0, 1, 0)) if abs(axis.y) < 0.8 else Vector((1, 0, 0))
  u = (ref - axis * ref.dot(axis)).normalized()
  v = axis.cross(u)
  stations = (
    (-0.02, knob_a * 0.55, knob_a * 0.42),
    (0.03, knob_a * 1.08, knob_a * 0.72),
    (0.12, knob_a * 0.72, knob_a * 0.62),
    (0.24, radius * 1.06, radius * 0.96),
    (0.76, radius, radius * 0.94),
    (0.88, knob_b * 0.72, knob_b * 0.62),
    (0.97, knob_b * 1.08, knob_b * 0.72),
    (1.02, knob_b * 0.55, knob_b * 0.42),
  )
  rings = []
  for t, ru, rv in stations:
    c = a.lerp(b, t)
    rings.append([
      tuple(c + u * ru * math.cos(math.pi / n + math.tau * k / n) + v * rv * math.sin(math.pi / n + math.tau * k / n))
      for k in range(n)
    ])
  shape.loft(rings, lambda band, side: mat_ends if band in (0, 1, 5, 6) else mat_shaft, caps=(True, True))


def add_tooth(shape, pos, direction, length, width, depth, mat, yaw=0.0):
  """Chiseled slightly irregular low-poly tooth."""
  d = Vector(direction).normalized()
  right = Vector((math.cos(yaw), math.sin(yaw), 0.0))
  fwd = Vector((-math.sin(yaw), math.cos(yaw), 0.0))
  p0 = Vector(pos)
  p1 = p0 + d * (length * 0.65)
  p2 = p0 + d * length
  rings = []
  for p, ws, ds in ((p0, 1.0, 1.0), (p1, 0.90, 0.86), (p2, 0.54, 0.42)):
    hw, hd = width * 0.5 * ws, depth * 0.5 * ds
    rings.append([
      tuple(p - right * hw - fwd * hd),
      tuple(p + right * hw - fwd * hd),
      tuple(p + right * hw + fwd * hd),
      tuple(p - right * hw + fwd * hd),
    ])
  shape.loft(rings, mat, caps=(True, True))


def add_tatter(shape, top_l, top_r, bot_l, bot_r, tip, thickness, mat_out, mat_in):
  """Thick faceted jagged cloth strip hanging from an edge."""
  tl, tr, bl, br, tp = map(Vector, (top_l, top_r, bot_l, bot_r, tip))
  tm = tl.lerp(tr, 0.5)
  bm = bl.lerp(br, 0.5)
  rows = [
    [tl, tm, tr],
    [bl, bm, br],
    [bl.lerp(tp, 0.68), tp, br.lerp(tp, 0.68)],
  ]
  solid_shell(shape, rows, thickness, mat_out, mat_inner=mat_in, mat_edge=mat_in)


# --- 1. Gaunt Head, Articulated Jaw, Hair & Sombrero Llanero ---------------------------------
def head_point(z, phi, grow=0.0):
  """Parametric desiccated horror skull/upper-face surface (base around z=2.87 to crown z=3.27)."""
  stations = (
    (2.872, 0.068, 0.094, 0.080, 0.036),  # Upper palate / skull base behind jaw
    (2.918, 0.088, 0.114, 0.096, 0.034),  # Upper lip / maxilla
    (2.966, 0.104, 0.124, 0.114, 0.032),  # Hollow cheeks
    (3.025, 0.128, 0.136, 0.132, 0.032),  # High sculpted cheekbones
    (3.076, 0.124, 0.130, 0.142, 0.034),  # Deep eye-socket line
    (3.128, 0.132, 0.146, 0.148, 0.036),  # Heavy overhanging brow ridge
    (3.178, 0.124, 0.132, 0.144, 0.038),  # Gaunt forehead
    (3.222, 0.106, 0.110, 0.126, 0.040),  # Upper cranium
    (3.258, 0.070, 0.072, 0.084, 0.042),  # Dome
    (3.276, 0.026, 0.026, 0.032, 0.042),  # Apex
  )
  for s0, s1 in zip(stations, stations[1:]):
    if z <= s1[0]:
      t = max(0.0, min(1.0, (z - s0[0]) / max(1e-6, s1[0] - s0[0])))
      break
  else:
    s0, s1, t = stations[-2], stations[-1], 1.0
  a, f, b, yc = (u + (v - u) * t for u, v in zip(s0[1:], s1[1:]))
  abs_phi = abs(math.atan2(math.sin(phi), math.cos(phi)))
  s, c = math.sin(phi), math.cos(phi)

  relief = 0.0
  if c > -0.2:
    # Deeply sunken orbital sockets
    orb = math.exp(-((z - 3.074) / 0.026) ** 2) * math.exp(-((abs_phi - 0.42) / 0.22) ** 2)
    relief -= 0.036 * orb
    # Heavy furrowed brow ridge drooping angrily down toward the nose bridge
    brow_z = 3.124 - 0.018 * math.exp(-(abs_phi / 0.28) ** 2)
    brow = math.exp(-((z - brow_z) / 0.020) ** 2) * math.exp(-(abs_phi / 0.74) ** 2)
    relief += 0.024 * brow
    # High integrated zygomatic cheekbones (sculpted directly into skull, zero floating step)
    cheek = math.exp(-((z - 3.024) / 0.022) ** 2) * math.exp(-((abs_phi - 0.64) / 0.26) ** 2)
    relief += 0.022 * cheek
    # Severely emaciated hollow cheeks below cheekbones
    hollow = math.exp(-((z - 2.956) / 0.030) ** 2) * math.exp(-((abs_phi - 0.70) / 0.28) ** 2)
    relief -= 0.026 * hollow
    # Sunken temples
    temple = math.exp(-((z - 3.135) / 0.034) ** 2) * math.exp(-((abs_phi - 1.15) / 0.24) ** 2)
    relief -= 0.015 * temple
    # Gaunt maxilla / upper lip ridge
    maxilla = math.exp(-((z - 2.926) / 0.024) ** 2) * math.exp(-(abs_phi / 0.44) ** 2)
    relief += 0.015 * maxilla

  power = 2.35
  px = (a + grow + relief * 0.65) * math.copysign(abs(s) ** (2.0 / power), s)
  depth = (f if c > 0 else b) + grow + relief
  py = yc - depth * math.copysign(abs(c) ** (2.0 / power), c)
  return (px, py, z)


def build_head_and_hat(shape, tag, M):
  # --- Upper head & skull ---
  tag("head")
  n_ring = 16
  phis = [math.tau * (k + 0.5) / n_ring for k in range(n_ring)]
  zs = (2.872, 2.918, 2.966, 3.025, 3.076, 3.128, 3.178, 3.222, 3.258, 3.276)
  rings = [[head_point(z, phi) for phi in phis] for z in zs]

  def skull_mat(band, side):
    phi = phis[side]
    abs_phi = abs(math.atan2(math.sin(phi), math.cos(phi)))
    z_mid = 0.5 * (zs[band] + zs[band + 1])
    if 3.04 < z_mid < 3.11 and 0.16 < abs_phi < 0.72:
      return M["skin_dark"]
    if 2.92 < z_mid < 3.01 and 0.42 < abs_phi < 1.05:
      return M["skin_mid"]
    return M["skin_pale"]

  shape.loft(rings, skull_mat, caps=(True, True))

  # Deep dark inner mouth / gullet cavity behind upper teeth (stays solid when jaw opens 46°)
  shape.tube([
    ((0.0, 0.018, 2.976), 0.088, 0.068),
    ((0.0, -0.022, 2.926), 0.076, 0.056),
    ((0.0, -0.044, 2.866), 0.058, 0.042),
  ], M["socket"], n=8, side=(1, 0, 0))

  # Gaunt aquiline desiccated nose with carved dark nostrils
  nose_verts = [
    (0.0, -0.106, 3.104),    # 0 bridge top
    (-0.013, -0.128, 3.058), # 1 mid left
    (0.013, -0.128, 3.058),  # 2 mid right
    (0.0, -0.154, 3.010),    # 3 sharp aquiline tip
    (-0.025, -0.118, 3.004), # 4 left flare
    (0.025, -0.118, 3.004),  # 5 right flare
    (0.0, -0.120, 2.990),    # 6 septum bottom
    (-0.019, -0.094, 3.046), # 7 left cheek root
    (0.019, -0.094, 3.046),  # 8 right cheek root
  ]
  shape.add(
    nose_verts,
    [(0, 1, 3), (0, 3, 2), (1, 7, 4), (1, 4, 3), (2, 3, 5), (2, 5, 8), (3, 4, 6), (3, 6, 5)],
    M["skin_pale"],
  )
  for side in (-1, 1):
    shape.box((side * 0.012 - 0.007, -0.125, 2.992), (side * 0.012 + 0.007, -0.102, 3.012), M["socket"])

  # Deep recessed dark orbital cups + sharp glowing predatory eyes + scowling bony brow ridges
  for side in (-1, 1):
    soc_pts = [
      (side * 0.026, -0.098, 3.056),
      (side * 0.054, -0.106, 3.092),
      (side * 0.092, -0.088, 3.096),
      (side * 0.102, -0.068, 3.064),
      (side * 0.080, -0.084, 3.042),
      (side * 0.044, -0.098, 3.044),
    ]
    soc_back = [(p[0] * 0.88, p[1] + 0.028, p[2]) for p in soc_pts]
    n_s = len(soc_pts)
    s_faces = [tuple(range(n_s)) if side > 0 else tuple(reversed(range(n_s)))]
    for k in range(n_s):
      nk = (k + 1) % n_s
      s_faces.append((k, nk, n_s + nk, n_s + k))
    shape.add(soc_pts + soc_back, s_faces, M["socket"])

    # Slanted razor-sharp glowing eye ("eye_glow" controlled dynamically by silbon_enemy.cpp)
    ec = Vector((side * 0.063, -0.106, 3.069))
    eye_front = [
      ec + Vector((-side * 0.025, -0.008, -0.006)),
      ec + Vector((-side * 0.002, -0.013, 0.010)),
      ec + Vector((side * 0.026, 0.004, 0.007)),
      ec + Vector((side * 0.002, -0.010, -0.009)),
    ]
    eye_back = [p + Vector((0.0, 0.018, 0.0)) for p in eye_front]
    ef = [
      (0, 1, 2, 3) if side > 0 else (3, 2, 1, 0),
      (4, 7, 6, 5) if side > 0 else (5, 6, 7, 4),
      (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0),
    ]
    shape.add(eye_front + eye_back, ef, M["eye_glow"])

    # Heavy bony supraorbital brow slanting menacingly inward toward the glabella
    shape.tube([
      ((side * 0.010, -0.126, 3.090), 0.015, 0.012),
      ((side * 0.056, -0.128, 3.116), 0.020, 0.014),
      ((side * 0.104, -0.102, 3.128), 0.017, 0.012),
      ((side * 0.128, -0.048, 3.112), 0.009, 0.008),
    ], M["skin_pale"], n=5)

    # Gaunt flat low-poly ears tucked behind the jaw
    ear_o = [
      (side * 0.118, 0.032, 2.985),
      (side * 0.144, 0.044, 3.005),
      (side * 0.150, 0.054, 3.055),
      (side * 0.142, 0.048, 3.096),
      (side * 0.120, 0.030, 3.094),
    ]
    ear_i = [(side * 0.108, p[1] - 0.006, p[2]) for p in ear_o]
    ne = len(ear_o)
    ear_f = [tuple(range(ne)), tuple(range(2 * ne - 1, ne - 1, -1))]
    for k in range(ne):
      nk = (k + 1) % ne
      ear_f.append((k, nk, ne + nk, ne + k))
    shape.add(ear_o + ear_i, ear_f, M["skin_mid"])

  # Desiccated dark shriveled upper lip curling slightly over yellowed irregular upper teeth
  upper_lip = []
  for deg in (-66, -44, -22, 0, 22, 44, 66):
    rad = math.radians(deg)
    droop = -0.012 * (abs(deg) / 66.0) ** 1.4  # Downward scowl at mouth corners (never smiling!)
    upper_lip.append(((0.076 * math.sin(rad), -0.024 - 0.086 * math.cos(rad), 2.936 + droop), 0.013, 0.012))
  shape.tube(upper_lip, M["lip_dark"], n=5)
  upper_gum = []
  for deg in (-58, -36, -18, 0, 18, 36, 58):
    rad = math.radians(deg)
    upper_gum.append(((0.068 * math.sin(rad), -0.022 - 0.075 * math.cos(rad), 2.924), 0.010, 0.009))
  shape.tube(upper_gum, M["gums"], n=5)
  for idx, deg in enumerate((-50, -33, -16, -2, 16, None, 44)):
    if deg is None:
      continue
    rad = math.radians(deg)
    tx = 0.068 * math.sin(rad)
    ty = -0.023 - 0.077 * math.cos(rad)
    tlen = 0.026 if idx in (1, 6) else 0.021
    add_tooth(shape, (tx, ty, 2.923), (0.0, -0.06, -1.0), tlen, 0.014, 0.010, M["teeth_old"], yaw=rad)

  # Straggling dark greasy hair locks spilling from beneath the back, nape & temples of the hat
  hair_locks = [
    # (phi_deg, length, width, out_flare)
    (-82, 0.20, 0.018, 0.020),   # Thin temple lock framing right cheek
    (-108, 0.25, 0.026, 0.032),
    (-132, 0.31, 0.030, 0.036),
    (-156, 0.35, 0.034, 0.032),
    (180, 0.37, 0.036, 0.028),
    (154, 0.32, 0.032, 0.034),
    (130, 0.29, 0.028, 0.036),
    (106, 0.23, 0.024, 0.030),
    (80, 0.18, 0.017, 0.018),    # Thin temple lock framing left cheek
  ]
  for deg, hlen, hw, flare in hair_locks:
    rad = math.radians(deg)
    top = Vector(head_point(3.162, rad, grow=0.008))
    out = Vector((math.sin(rad), -math.cos(rad), 0.0)).normalized()
    mid = top + out * (flare * 0.72) + Vector((0, 0.014, -hlen * 0.52))
    tip = top + out * flare + Vector((0, 0.028, -hlen))
    shape.tube([(top, hw, hw * 0.55), (mid, hw * 0.70, hw * 0.42), (tip, 0.003, 0.003)], M["hair_dark"], n=4)

  # --- Battered Wide-Brimmed Sombrero Llanero (tilted menacingly forward ~6° over his eyes!) ---
  hat_pivot = Vector((0.0, 0.030, 3.168))
  hat_tilt = (
    Matrix.Translation(hat_pivot)
    @ Matrix.Rotation(math.radians(-6.5), 4, "X")  # Tilts front brim (-Y) DOWN over brow!
    @ Matrix.Rotation(math.radians(2.5), 4, "Y")   # Slight rakish sinister lean
    @ Matrix.Translation(-hat_pivot)
  )
  hat_z0 = 3.172
  hat_cy = 0.030
  n_hat = 22
  hat_phis = [math.tau * (k + 0.5) / n_hat for k in range(n_hat)]

  def brim_shape(phi):
    c, s = math.cos(phi), math.sin(phi)
    base_r = 0.645 * (0.92 + 0.10 * (s * s))
    # Dramatic front visor dip, authentic llanero side curl up, sagging weathered back
    warp = (
      -0.105 * max(0.0, c) ** 1.35
      + 0.072 * (s * s)
      - 0.044 * max(0.0, -c) ** 1.45
      + 0.016 * math.sin(3.0 * phi + 0.4)
    )
    notch = 0.0
    for n_ang, n_w, n_depth in ((0.58, 0.14, 0.095), (-1.12, 0.16, 0.105), (2.46, 0.15, 0.078)):
      diff = math.atan2(math.sin(phi - n_ang), math.cos(phi - n_ang))
      if abs(diff) < n_w:
        notch = max(notch, n_depth * (1.0 - abs(diff) / n_w))
    return base_r - notch, warp

  hat_rings = []
  ring_kinds = []

  # 1. Lower, sharper pinched Venezuelan llanero crown (copa) with deep central valley crease
  for r_s, z_c, pinch in (
    (0.032, 3.382, 0.0),
    (0.108, 3.412, 0.022),
    (0.142, 3.372, 0.028),
    (0.158, 3.298, 0.016),
    (0.168, 3.232, 0.0),   # Top of hatband
    (0.175, 3.188, 0.0),   # Bottom of hatband / brim root
  ):
    pts = []
    for phi in hat_phis:
      s, c = math.sin(phi), math.cos(phi)
      # Front-side llanero pinch dents + deep front-to-back crease
      dent = pinch * math.exp(-((abs(phi) - 0.56) / 0.34) ** 2)
      crease = -0.032 * (1.0 - abs(s) ** 1.1) if z_c > 3.36 else 0.0
      rx = max(0.014, r_s * 0.93 - dent)
      ry = max(0.014, r_s * 1.10 - dent * 0.45)
      pts.append((rx * s, hat_cy - ry * c, z_c + crease))
    hat_rings.append(pts)
    ring_kinds.append("crown_top" if z_c > 3.36 else ("crown" if z_c > 3.24 else "band"))

  # 2. Brim top surface + beveled weathered rim + shadowed underside (NO checkerboard!)
  brim_stations = (
    (0.36, 0.012, 0.26, "brim_inner"),
    (0.74, 0.008, 0.70, "brim_mid"),
    (1.00, 0.006, 1.00, "brim_outer"),
    (0.99, -0.013, 1.00, "brim_under"),
    (0.66, -0.015, 0.64, "brim_under"),
    (0.28, -0.009, 0.18, "brim_under"),
    (0.22, -0.034, 0.04, "brim_under"),
  )
  for frac, dz_thick, w_scale, kind in brim_stations:
    pts = []
    for phi in hat_phis:
      s, c = math.sin(phi), math.cos(phi)
      r_outer, warp = brim_shape(phi)
      r_inner = 0.166
      r = r_inner + (r_outer - r_inner) * frac
      slope = -0.020 * frac
      pts.append((r * s, hat_cy - r * c, hat_z0 + 0.018 + slope + warp * w_scale + dz_thick))
    hat_rings.append(pts)
    ring_kinds.append(kind)

  def hat_mat(band, side):
    k0, k1 = ring_kinds[band], ring_kinds[band + 1]
    if k0 == "band" and k1 == "band":
      return M["hat_band"]
    if "under" in k0 or "under" in k1:
      return M["straw_dark"]
    if k0 == "brim_outer":
      return M["straw_dark"]
    if k0 == "brim_mid":
      return M["straw_mid"]  # Weathered darker outer brim ring
    if k0 == "crown_top":
      return M["straw_mid"]  # Shadowed central valley crease
    return M["straw_light"]

  shape.loft(hat_rings, hat_mat, caps=(True, True), at=hat_tilt)

  # Raised leather hatband strap & knot with two frayed dangling tie-tails at back-right
  band_rings = []
  for z_b, r_b in ((3.235, 0.175), (3.190, 0.182)):
    band_rings.append([
      (r_b * 0.93 * math.sin(phi), hat_cy - r_b * 1.10 * math.cos(phi), z_b)
      for phi in hat_phis
    ])
  shape.loft(band_rings, M["hat_band"], caps=(False, False), at=hat_tilt)
  for dx, drop, sweep in ((-0.035, 0.15, 0.05), (0.018, 0.21, 0.08)):
    p0 = hat_tilt @ Vector((-0.11 + dx, hat_cy + 0.16, 3.21))
    p1 = hat_tilt @ Vector((-0.14 + dx, hat_cy + 0.22 + sweep, 3.20 - drop * 0.5))
    p2 = hat_tilt @ Vector((-0.16 + dx, hat_cy + 0.24 + sweep * 1.4, 3.20 - drop))
    shape.tube([(p0, 0.014, 0.008), (p1, 0.012, 0.006), (p2, 0.004, 0.004)], M["hat_band"], n=4)

  # --- Articulated Lower Jaw ("jaw" bone, pivots at (0, -0.04, 2.95)) ---
  tag("jaw")
  jaw_path = [
    ((0.086, -0.004, 2.978), 0.019, 0.016),
    ((0.084, -0.024, 2.906), 0.025, 0.018),
    ((0.066, -0.074, 2.852), 0.023, 0.020),
    ((0.034, -0.112, 2.834), 0.023, 0.023),
    ((0.000, -0.126, 2.826), 0.025, 0.026),  # Sharp pointed gaunt chin
    ((-0.034, -0.112, 2.834), 0.023, 0.023),
    ((-0.066, -0.074, 2.852), 0.023, 0.020),
    ((-0.084, -0.024, 2.906), 0.025, 0.018),
    ((-0.086, -0.004, 2.978), 0.019, 0.016),
  ]
  shape.tube(jaw_path, M["skin_pale"], n=6, side=(0, 0, 1))

  # Under-chin dark skin wedge
  shape.tube([
    ((0.0, -0.024, 2.870), 0.060, 0.018),
    ((0.0, -0.076, 2.846), 0.048, 0.018),
    ((0.0, -0.114, 2.834), 0.026, 0.015),
  ], M["skin_mid"], n=6, side=(1, 0, 0))

  # Thin shriveled lower lip rim + lower gums + jagged irregular lower teeth
  lower_lip = []
  for deg in (-58, -36, -18, 0, 18, 36, 58):
    rad = math.radians(deg)
    lower_lip.append(((0.068 * math.sin(rad), -0.026 - 0.082 * math.cos(rad), 2.860), 0.011, 0.010))
  shape.tube(lower_lip, M["lip_dark"], n=5)
  lower_gum = []
  for deg in (-54, -34, -16, 0, 16, 34, 54):
    rad = math.radians(deg)
    lower_gum.append(((0.062 * math.sin(rad), -0.027 - 0.072 * math.cos(rad), 2.864), 0.009, 0.008))
  shape.tube(lower_gum, M["gums"], n=5)
  for idx, deg in enumerate((-46, -28, None, -8, 10, 28, 44)):
    if deg is None:
      continue
    rad = math.radians(deg)
    tx = 0.062 * math.sin(rad)
    ty = -0.029 - 0.074 * math.cos(rad)
    tlen = 0.024 if idx in (0, 5) else 0.020
    add_tooth(shape, (tx, ty, 2.866), (0.0, -0.06, 1.0), tlen, 0.013, 0.010, M["teeth_old"], yaw=rad)


# --- 2. Emaciated Neck, Crimson Neckerchief, Bare Ribs, Spine & Torn Llanero Shirt -----------
def build_neck_and_torso(shape, tag, M):
  # Corded emaciated neck
  tag("neck", "head", "chest")
  shape.tube([
    ((0.0, 0.036, 2.54), 0.076, 0.070),
    ((0.0, 0.042, 2.66), 0.060, 0.060),
    ((0.0, 0.042, 2.79), 0.055, 0.057),
    ((0.0, 0.038, 2.92), 0.063, 0.065),
  ], M["skin_pale"], n=8, side=(1, 0, 0))

  # Prominent sternocleidomastoid tendons & knobby Adam's apple
  tag("neck", "chest")
  for side in (-1, 1):
    shape.tube([
      ((side * 0.022, -0.028, 2.57), 0.014, 0.012),
      ((side * 0.045, 0.012, 2.72), 0.013, 0.011),
      ((side * 0.060, 0.048, 2.86), 0.010, 0.009),
    ], M["skin_mid"], n=4)
  shape.tube([
    ((0.0, -0.024, 2.74), 0.017, 0.017),
    ((0.0, -0.034, 2.77), 0.019, 0.019),
    ((0.0, -0.020, 2.81), 0.013, 0.013),
  ], M["skin_pale"], n=5)

  # Faded crimson llanero neckerchief (pañuelo) knotted cleanly OVER collarbone (zero sternum clip!)
  tag("neck", "chest")
  scarf_rings = [
    ring(2.676, 0.088, 0.092, 0.088, y=0.036, n=10, power=2.2),
    ring(2.626, 0.118, 0.122, 0.106, y=0.032, n=10, power=2.2),
    ring(2.582, 0.106, 0.116, 0.092, y=0.028, n=10, power=2.2),
  ]
  shape.loft(scarf_rings, lambda b, s: M["scarf_red"] if b == 0 else M["scarf_dark"], caps=(True, True))
  # Asymmetric knotted bandana triangle draping forward-left OUTSIDE the sternum & clavicle!
  add_tatter(
    shape,
    (-0.048, -0.105, 2.615), (0.112, -0.092, 2.612),
    (-0.010, -0.146, 2.495), (0.115, -0.132, 2.488),
    (0.068, -0.150, 2.385),
    0.013, M["scarf_red"], M["scarf_dark"],
  )
  # Knot bump & two frayed tails fluttering down upper back
  shape.box((0.005, -0.128, 2.578), (0.052, -0.092, 2.618), M["scarf_dark"])
  for dx, drop in ((-0.034, 0.25), (0.040, 0.33)):
    shape.tube([
      ((dx, 0.112, 2.61), 0.022, 0.010),
      ((dx * 1.4, 0.150, 2.60 - drop * 0.55), 0.018, 0.008),
      ((dx * 1.7, 0.168, 2.60 - drop), 0.005, 0.005),
    ], M["scarf_dark"], n=4)

  # --- Starved Inner Core & Dark Thoracic Cavity ---
  tag("hips", "spine", "chest")
  core_rings = [
    ring(1.74, 0.142, 0.096, 0.104, y=0.005, n=10, power=2.3),
    ring(1.88, 0.128, 0.086, 0.094, y=0.012, n=10, power=2.3),
    ring(2.04, 0.114, 0.076, 0.086, y=0.018, n=10, power=2.3),
    ring(2.20, 0.136, 0.086, 0.100, y=0.020, n=10, power=2.3),
    ring(2.42, 0.156, 0.094, 0.112, y=0.022, n=10, power=2.3),
    ring(2.58, 0.168, 0.086, 0.102, y=0.024, n=10, power=2.3),
  ]

  def core_mat(band, side):
    if band in (2, 3, 4) and side in (0, 1, 8, 9):
      return M["cavity"]
    return M["skin_mid"] if band < 2 else M["skin_dark"]

  shape.loft(core_rings, core_mat, caps=(True, True))

  # --- Exposed Faceted Ribcage, Sternum, Clavicles & Knobby Dorsal Spine ---
  rib_defs = (
    (2.525, 0.186, 0.120, 152, 0.042),
    (2.445, 0.212, 0.132, 154, 0.056),
    (2.365, 0.216, 0.136, 150, 0.062),
    (2.288, 0.202, 0.126, 140, 0.060),
    (2.212, 0.176, 0.110, 114, 0.048),
  )
  tag("chest", "spine")
  for idx, (rz, rw, rd, reach, droop) in enumerate(rib_defs):
    for side in (1, -1):
      steps = 6
      broken = (side == -1 and idx == 2)
      pts = []
      for k in range(steps):
        if broken and k == 5:
          break
        ang = math.radians(14 + reach * k / (steps - 1))
        fall = droop * (1.0 - math.cos(ang)) * 0.5
        flare = 0.028 if (broken and k == 4) else 0.0
        px = side * (rw + flare) * math.sin(ang)
        py = 0.024 + (rd + flare) * math.cos(ang)
        pts.append(((px, py, rz - fall), 0.017 - k * 0.0012, 0.009))
      shape.tube(pts, M["bone_light"], n=4, side=(0, 0, 1))

  # Faceted Sternum (tucked cleanly behind neckerchief at z <= 2.55, seated into ribcage/core)
  shape.tube([
    ((0.0, -0.080, 2.548), 0.013, 0.026),
    ((0.0, -0.094, 2.470), 0.014, 0.030),
    ((0.0, -0.098, 2.365), 0.012, 0.022),
    ((0.0, -0.086, 2.275), 0.008, 0.008),
  ], M["bone_mid"], n=4, side=(0, 1, 0))

  # Sharp knobby Clavicles
  for side in (1, -1):
    tag("chest", "shoulder_l" if side > 0 else "shoulder_r")
    shape.tube([
      ((side * 0.022, -0.090, 2.562), 0.015, 0.014),
      ((side * 0.145, -0.084, 2.592), 0.017, 0.015),
      ((side * 0.255, -0.040, 2.596), 0.019, 0.017),
      ((side * 0.350, -0.006, 2.580), 0.024, 0.020),
    ], M["bone_light"], n=5)

  # Knobby dorsal vertebrae + protruding spinous spikes pushing through back rip
  for vz in (1.92, 2.00, 2.08, 2.16, 2.24, 2.32, 2.40, 2.48, 2.56, 2.64):
    bone_tag = ("hips", "spine") if vz < 2.05 else (("spine", "chest") if vz < 2.35 else ("chest", "neck"))
    tag(*bone_tag)
    vy = 0.098 + 0.024 * math.sin((vz - 1.92) * 3.8)
    shape.tube([((0.0, vy, vz - 0.022), 0.028, 0.026), ((0.0, vy, vz + 0.022), 0.028, 0.026)], M["bone_mid"], n=5)
    shape.tube([
      ((0.0, vy + 0.015, vz + 0.008), 0.014, 0.010),
      ((0.0, vy + 0.068, vz - 0.018), 0.005, 0.005),
    ], M["bone_light"], n=4)

  # --- Shredded Weathered Llanero Shirt (organic sloped shoulders + jagged torn front + hanging coat-tails) ---
  tag("hips", "spine", "chest")
  for side in (1, -1):
    # Irregular jagged tear profile down front chest & back spine
    shirt_stations = (
      (1.86, 0.178, 0.128, 0.132, 34 if side > 0 else 48, 168),
      (2.00, 0.164, 0.118, 0.126, 60 if side > 0 else 40, 164),
      (2.18, 0.202, 0.142, 0.146, 50 if side > 0 else 68, 158),
      (2.36, 0.236, 0.154, 0.156, 68 if side > 0 else 52, 160),
      (2.50, 0.268, 0.146, 0.152, 42 if side > 0 else 48, 166),
      (2.59, 0.232, 0.120, 0.130, 26, 173),
    )
    rows = []
    for rz, rw, fd, bd, a0, a1 in shirt_stations:
      row = []
      for k in range(7):
        t = k / 6.0
        deg = a0 + (a1 - a0) * t
        phi = side * math.radians(deg)
        s, c = math.sin(phi), math.cos(phi)
        fold = 0.015 * math.sin(5.0 * phi + rz * 6.5)
        px = (rw + fold) * math.copysign(abs(s) ** 0.86, s)
        depth = (fd if c > 0 else bd) + fold * 0.7
        py = 0.020 - depth * math.copysign(abs(c) ** 0.86, c)
        row.append((px, py, rz))
      if side < 0:
        row.reverse()
      rows.append(row)
    solid_shell(
      shape, rows, 0.015,
      M["shirt_light"], mat_inner=M["shirt_grime"], mat_edge=M["shirt_mid"],
      inward_dir=lambda p, r, c: Vector((-p.x, 0.02 - p.y, 0.0)).normalized(),
    )

    # 3 weathered loose wooden buttons sewn firmly along the left torn shirt placket
    if side > 0:
      for bz, bx, by in ((2.52, 0.145, -0.104), (2.22, 0.148, -0.102), (1.94, 0.126, -0.092)):
        shape.box((bx - 0.012, by - 0.010, bz - 0.012), (bx + 0.012, by + 0.014, bz + 0.012), M["button"])

    # Jagged hanging shirt coat-tails draping around sides, front-hips AND back over the belt!
    tag("hips", "spine")
    tatter_specs = (
      (26, 62, 0.28, 0.040),   # Front-side coat-tail draping over belt/hip
      (64, 102, 0.42, 0.045),
      (104, 140, 0.34, 0.038),
      (142, 172, 0.46, 0.035),
    ) if side > 0 else (
      (34, 72, 0.36, 0.042),
      (74, 114, 0.26, 0.035),
      (116, 150, 0.44, 0.040),
      (152, 174, 0.35, 0.035),
    )
    for idx_t, (d0, d1, drop, flare) in enumerate(tatter_specs):
      p0 = math.radians(side * d0)
      p1 = math.radians(side * d1)
      pm = 0.5 * (p0 + p1)
      r_top = 0.215  # Clears the belt cleanly with zero clipping!
      r_bot = 0.215 + flare
      tl = (r_top * math.sin(p0), 0.012 - r_top * 0.72 * math.cos(p0), 1.90)
      tr = (r_top * math.sin(p1), 0.012 - r_top * 0.72 * math.cos(p1), 1.90)
      bl = (r_bot * math.sin(p0), 0.012 - r_bot * 0.75 * math.cos(p0), 1.90 - drop * 0.60)
      br = (r_bot * math.sin(p1), 0.012 - r_bot * 0.75 * math.cos(p1), 1.90 - drop * 0.60)
      tp = ((r_bot + 0.02) * math.sin(pm), 0.012 - (r_bot + 0.02) * 0.78 * math.cos(pm), 1.90 - drop)
      if side < 0:
        tl, tr = tr, tl
        bl, br = br, bl
      mat_o = M["shirt_mid"] if idx_t % 2 == 0 else M["shirt_grime"]
      add_tatter(shape, tl, tr, bl, br, tp, 0.012, mat_o, M["shirt_grime"])

    # Organic sloped shoulder cap & ragged sleeves (NO blocky football pads! Asymmetric length)
    tag("chest", "shoulder_l" if side > 0 else "shoulder_r", "upper_arm_l" if side > 0 else "upper_arm_r")
    sh = Vector((side * SHOULDER[0], SHOULDER[1], SHOULDER[2]))
    el = Vector((side * ELBOW[0], ELBOW[1], ELBOW[2]))
    arm_dir = (el - sh).normalized()
    sleeve_len = 0.58 if side < 0 else 0.44  # Right sleeve longer near elbow; left ripped higher!
    shape.tube([
      ((side * 0.19, 0.022, 2.595), 0.095, 0.098),   # Slopes smoothly from neck/collar
      ((side * 0.28, 0.014, 2.592), 0.092, 0.096),   # Natural sloped deltoid cap
      (sh + Vector((0, 0.004, 0.004)), 0.084, 0.088),
      (sh + arm_dir * 0.16, 0.078, 0.078),
      (sh + arm_dir * (sleeve_len * 0.72), 0.072, 0.072),
      (sh + arm_dir * sleeve_len, 0.082, 0.078),     # Flared ragged sleeve end
    ], M["shirt_light"], n=8)
    # 4 hanging jagged sleeve shreds dangling past torn cuff
    cuff_c = sh + arm_dir * (sleeve_len - 0.02)
    for k, ang_d in enumerate((-50, 40, 140, 230)):
      ang = math.radians(ang_d)
      u_off = Vector((0.0, math.cos(ang), math.sin(ang))) * 0.074
      base = cuff_c + u_off
      tip = base + arm_dir * (0.14 + 0.06 * (k % 2)) + Vector((side * 0.022, 0.0, -0.045))
      shape.tube([(base, 0.026, 0.010), (base.lerp(tip, 0.55), 0.020, 0.008), (tip, 0.004, 0.004)], M["shirt_mid"], n=4)

  # High torn stand-up liquiliqui collar framing the back/sides of neck
  tag("chest", "neck")
  collar_rows = []
  for cz, cr in ((2.58, 0.128), (2.675, 0.118)):
    collar_rows.append([
      (cr * math.sin(math.radians(a)), 0.034 - cr * 0.92 * math.cos(math.radians(a)), cz)
      for a in range(42, 319, 28)
    ])
  solid_shell(
    shape, collar_rows, 0.013,
    M["shirt_light"], mat_inner=M["shirt_grime"], mat_edge=M["shirt_mid"],
    inward_dir=lambda p, r, c: Vector((-p.x, 0.034 - p.y, 0.0)).normalized(),
  )


# --- 3. Pelvis, Belt, Tattered Trousers, Gaunt Shins & Grounded Bare Feet --------------------
def build_lower_body(shape, tag, M):
  # Tapered anatomical pelvis / upper trousers (smooth V-groin, no boxy rectangle!)
  tag("hips")
  pelvis_rings = [
    ring(1.60, 0.105, 0.095, 0.108, y=0.005, n=12, power=2.1),  # Narrow tapered crotch base
    ring(1.69, 0.195, 0.128, 0.142, y=0.005, n=12, power=2.2),  # Lower hip curve
    ring(1.78, 0.214, 0.136, 0.148, y=0.006, n=12, power=2.2),  # Hip crest
    ring(1.88, 0.198, 0.128, 0.136, y=0.008, n=12, power=2.2),  # Waist under belt
    ring(1.94, 0.174, 0.116, 0.122, y=0.010, n=12, power=2.2),  # Upper waistband overlap
  ]
  shape.loft(pelvis_rings, lambda b, s: M["pants_dark"] if b == 0 else M["pants_mid"], caps=(True, True))

  # Crooked worn leather belt + tarnished brass buckle + knotted waist rope
  belt_rings = [
    ring(1.835, 0.212, 0.140, 0.146, y=0.008, n=12, power=2.2),
    ring(1.915, 0.204, 0.135, 0.142, y=0.009, n=12, power=2.2),
  ]
  shape.loft(belt_rings, M["belt"], caps=(True, True))
  shape.box((-0.052, -0.150, 1.832), (0.046, -0.124, 1.918), M["buckle"])
  shape.box((-0.030, -0.154, 1.852), (0.024, -0.126, 1.898), M["pants_dark"])
  shape.tube([
    ((0.056, -0.138, 1.872), 0.021, 0.009),
    ((0.084, -0.140, 1.720), 0.019, 0.008),
    ((0.094, -0.136, 1.615), 0.011, 0.005),
  ], M["belt"], n=4)
  # Coiled rope tail hanging from left hip belt
  shape.tube([
    ((0.208, -0.02, 1.87), 0.017, 0.017),
    ((0.232, -0.01, 1.68), 0.014, 0.014),
    ((0.226, 0.01, 1.50), 0.012, 0.012),
    ((0.230, 0.02, 1.44), 0.007, 0.007),
  ], M["rope"], n=5)

  # Legs: looser worn trouser folds around upper thigh tapering into asymmetric shredded mid-calf cuffs
  for side_sign, side in ((1, "_l"), (-1, "_r")):
    hip = Vector((side_sign * HIP[0], HIP[1], HIP[2]))
    knee = Vector((side_sign * KNEE[0], KNEE[1], KNEE[2]))
    ankle = Vector((side_sign * ANKLE[0], ANKLE[1], ANKLE[2]))

    tag("hips", "upper_leg" + side, "lower_leg" + side)
    cuff_t = 0.42 if side_sign > 0 else 0.56
    cuff_pos = knee.lerp(ankle, cuff_t)
    shape.tube([
      (hip + Vector((0, 0, 0.08)), 0.122, 0.124),
      (hip.lerp(knee, 0.24), 0.114, 0.118),
      (hip.lerp(knee, 0.62), 0.096, 0.102),
      (knee + Vector((0, -0.010, 0.04)), 0.090, 0.092),
      (knee + Vector((0, -0.006, -0.04)), 0.088, 0.090),
      (knee.lerp(ankle, 0.24), 0.086, 0.088),
      (cuff_pos, 0.080, 0.082),
    ], M["pants_mid"], n=8)

    # Exposed bony patella poking through a rip on the right knee
    if side_sign < 0:
      tag("upper_leg_r", "lower_leg_r")
      shape.tube([
        (knee + Vector((0.0, -0.082, 0.045)), 0.042, 0.024),
        (knee + Vector((0.0, -0.096, 0.005)), 0.046, 0.028),
        (knee + Vector((0.0, -0.078, -0.038)), 0.034, 0.022),
      ], M["skin_pale"], n=6, side=(1, 0, 0))

    # Jagged torn trouser strips dangling around the shin cuff
    tag("lower_leg" + side)
    for k, ang_d in enumerate((0, 60, 120, 180, 240, 300)):
      ang = math.radians(ang_d + (18 if side_sign < 0 else 0))
      off = Vector((math.cos(ang) * 0.076, math.sin(ang) * 0.076, 0.0))
      drop = 0.09 + 0.07 * ((k * 2 + (1 if side_sign < 0 else 0)) % 3)
      shape.tube([
        (cuff_pos + off + Vector((0, 0, 0.025)), 0.026, 0.010),
        (cuff_pos + off * 1.09 + Vector((0, 0, -drop * 0.55)), 0.020, 0.008),
        (cuff_pos + off * 1.13 + Vector((0, 0, -drop)), 0.004, 0.004),
      ], M["pants_dark"], n=4)

    # Painfully thin, sinewy bare lower shins
    tag("lower_leg" + side, "foot" + side)
    shape.tube([
      (knee.lerp(ankle, 0.16), 0.058, 0.062),
      (knee.lerp(ankle, 0.52), 0.050, 0.056),
      (knee.lerp(ankle, 0.80), 0.040, 0.044),
      (ankle + Vector((0, 0, 0.01)), 0.046, 0.044),
      (ankle + Vector((0, 0.008, -0.045)), 0.044, 0.046),
    ], M["skin_pale"], n=7)
    shape.tube([
      (knee.lerp(ankle, 0.34) + Vector((0, -0.045, 0)), 0.018, 0.016),
      (knee.lerp(ankle, 0.78) + Vector((0, -0.036, 0)), 0.014, 0.014),
      (ankle + Vector((0, -0.032, 0.01)), 0.014, 0.012),
    ], M["skin_mid"], n=4)

    # Grounded gaunt bare foot: flat bottom strictly at z = 0.000!
    tag("foot" + side, "toes" + side)
    fx = side_sign * ANKLE[0]
    foot_stations = (
      (0.088, 0.004, 0.082, 0.042, 0.044),
      (0.035, 0.000, 0.118, 0.046, 0.048),
      (-0.045, 0.006, 0.096, 0.042, 0.050),
      (-0.128, 0.000, 0.066, 0.052, 0.058),
      (-0.185, 0.000, 0.048, 0.054, 0.058),
    )
    f_rings = []
    for py, zb, zt, wi, wo in foot_stations:
      xi, xo = fx - side_sign * wi, fx + side_sign * wo
      zm = zb + (zt - zb) * 0.52
      f_rings.append([
        (xi * 0.85 + fx * 0.15, py, zb),
        (xo * 0.85 + fx * 0.15, py, zb),
        (xo, py, zm),
        (xo * 0.72 + fx * 0.28, py, zt),
        (xi * 0.72 + fx * 0.28, py, zt),
        (xi, py, zm),
      ])
    shape.loft(f_rings, lambda b, s: M["skin_dark"] if s == 0 else M["skin_pale"], caps=(True, True))

    # 4 gaunt bony toes + dark claw-like toenails grounded cleanly at z >= 0.000
    tag("toes" + side, "foot" + side)
    toe_specs = (
      (-side_sign * 0.036, 0.115, 0.017, 0.016),
      (-side_sign * 0.010, 0.124, 0.014, 0.014),
      (side_sign * 0.016, 0.112, 0.013, 0.013),
      (side_sign * 0.040, 0.092, 0.012, 0.012),
    )
    for tx_off, tlen, rw, rh in toe_specs:
      p0 = Vector((fx + tx_off, -0.178, rh + 0.004))
      p1 = Vector((fx + tx_off * 1.12, -0.178 - tlen * 0.58, rh * 0.92 + 0.002))
      p2 = Vector((fx + tx_off * 1.20, -0.178 - tlen, rh * 0.65))
      shape.tube([(p0, rw, rh), (p1, rw * 0.88, rh * 0.85), (p2, rw * 0.65, rh * 0.62)], M["skin_pale"], n=5)
      nail_tip = Vector((p2.x, p2.y - 0.028, 0.003))
      shape.tube([(p2 + Vector((0, 0.006, 0.002)), rw * 0.58, rh * 0.45), (nail_tip, 0.003, 0.003)], M["claw"], n=4)


# --- 4. Impossibly Long Gaunt Arms, Left Gripping Hand & Right Razor Claw --------------------
def build_arms_and_hands(shape, tag, M):
  for side_sign, side in ((1, "_l"), (-1, "_r")):
    sh = Vector((side_sign * SHOULDER[0], SHOULDER[1], SHOULDER[2]))
    el = Vector((side_sign * ELBOW[0], ELBOW[1], ELBOW[2]))
    wr = Vector((side_sign * WRIST[0], WRIST[1], WRIST[2]))
    he = Vector((side_sign * HAND_END[0], HAND_END[1], HAND_END[2]))
    fe = Vector((side_sign * FINGER_END[0], FINGER_END[1], FINGER_END[2]))
    th = Vector((side_sign * THUMB_END[0], THUMB_END[1], THUMB_END[2]))

    # Bare emaciated arm with reinforced elbow rings for clean bending in GUARD & RAKE
    tag("shoulder" + side, "upper_arm" + side, "lower_arm" + side)
    shape.tube([
      (sh, 0.068, 0.068),
      (sh.lerp(el, 0.48), 0.054, 0.052),
      (sh.lerp(el, 0.80), 0.050, 0.048),
      (sh.lerp(el, 0.92), 0.054, 0.052),
      (el, 0.058, 0.056),  # Knobby skeletal elbow joint
      (el.lerp(wr, 0.08), 0.054, 0.050),
      (el.lerp(wr, 0.22), 0.048, 0.044),
      (el.lerp(wr, 0.56), 0.043, 0.037),
      (el.lerp(wr, 0.88), 0.036, 0.032),
      (wr, 0.044, 0.036),
    ], M["skin_pale"], n=8)

    # Sharp elbow olecranon point & forearm tendon ridges
    tag("upper_arm" + side, "lower_arm" + side)
    shape.tube([
      (el + Vector((0, 0.026, 0.024)), 0.026, 0.022),
      (el + Vector((side_sign * 0.015, 0.054, 0.004)), 0.016, 0.014),
      (el + Vector((0, 0.024, -0.034)), 0.018, 0.016),
    ], M["skin_mid"], n=5)
    tag("lower_arm" + side)
    for dy in (-0.018, 0.018):
      shape.tube([
        (el.lerp(wr, 0.12) + Vector((0, dy, 0)), 0.014, 0.012),
        (el.lerp(wr, 0.88) + Vector((0, dy * 0.85, 0)), 0.012, 0.010),
      ], M["skin_mid"], n=4)

    h_dir = (he - wr).normalized()
    h_front = Vector((0.0, -1.0, 0.0))
    h_palm = h_dir.cross(h_front).normalized()
    if h_palm.x * side_sign > 0:
      h_palm = -h_palm

    # Seamless tapered skeletal palm extending cleanly into knuckle bridge (no blocky step!)
    tag("hand" + side, "lower_arm" + side)
    palm_w = 0.072 if side_sign < 0 else 0.062
    shape.tube([
      (wr - h_dir * 0.042, 0.040, 0.028),
      (wr, 0.044, 0.027),
      (wr.lerp(he, 0.52) + h_palm * 0.004, palm_w * 0.88, 0.024),
      (he, palm_w, 0.021),
      (he + h_dir * 0.022 + h_palm * 0.005, palm_w * 0.86, 0.016),  # Knuckle overhang into fingers
    ], M["skin_pale"], n=6, side=tuple(h_palm))

    # Prominent bony metacarpal ridges on back of hand
    for k_off in (-0.040, -0.013, 0.014, 0.040):
      kb = wr.lerp(he, 0.24) + h_front * (k_off * 0.7) - h_palm * 0.015
      ke = he + h_dir * 0.010 + h_front * k_off - h_palm * 0.016
      shape.tube([(kb, 0.011, 0.009), (ke, 0.015, 0.012)], M["skin_mid"], n=4)

    tag("fingers" + side, "hand" + side)
    f_base_len = (fe - he).length
    if side_sign < 0:
      # RIGHT CLAW: 4 long splayed gnarled skeletal fingers + hooked dark/bloodstained talons
      finger_specs = (
        (0.046, 1.06, 0.036, 0.130, 0.016),
        (0.015, 1.24, 0.010, 0.150, 0.017),
        (-0.015, 1.15, -0.014, 0.138, 0.016),
        (-0.044, 0.95, -0.036, 0.115, 0.014),
      )
      for f_off, l_mul, splay, c_len, r0 in finger_specs:
        # Overlap 0.016m back into knuckle bridge so zero blunt step!
        kn = he - h_dir * 0.010 + h_front * f_off
        p1 = he + h_dir * (f_base_len * 0.48 * l_mul) + h_front * (splay * 0.5) + h_palm * 0.022
        p2 = he + h_dir * (f_base_len * 0.94 * l_mul) + h_front * splay + h_palm * 0.056
        shape.tube([
          (kn, r0 * 1.08, r0 * 0.96),
          (kn.lerp(p1, 0.52), r0 * 0.80, r0 * 0.78),
          (p1, r0 * 0.96, r0 * 0.90),
          (p1.lerp(p2, 0.52), r0 * 0.72, r0 * 0.70),
          (p2, r0 * 0.76, r0 * 0.72),
        ], M["skin_mid"], n=5, side=tuple(h_palm))
        # Hooked curved razor talon
        t_mid = p2 + h_dir * (c_len * 0.52) + h_front * (splay * 0.22) + h_palm * 0.058
        t_tip = p2 + h_dir * (c_len * 0.94) + h_front * (splay * 0.30) + h_palm * 0.112
        shape.tube([
          (p2 - h_dir * 0.012, r0 * 0.74, r0 * 0.66),
          (t_mid, r0 * 0.46, r0 * 0.42),
        ], M["claw"], n=4)
        shape.tube([
          (t_mid - (t_mid - p2).normalized() * 0.008, r0 * 0.45, r0 * 0.40),
          (t_tip, 0.002, 0.002),
        ], M["blood"], n=4)

      # Curved organic opposable right thumb with metacarpal root & hooked talon
      tag("thumb_r", "hand_r")
      t0 = wr.lerp(he, 0.26) + h_front * 0.028 + h_palm * 0.008
      t1 = wr.lerp(he, 0.62) + h_front * 0.068 + h_palm * 0.022
      t2 = th + h_front * 0.018 + h_dir * 0.028 + h_palm * 0.048
      t_claw = t2 + h_front * 0.012 + h_dir * 0.055 + h_palm * 0.088
      shape.tube([(t0, 0.024, 0.020), (t1, 0.019, 0.016), (t2, 0.014, 0.013)], M["skin_mid"], n=5)
      shape.tube([(t2 - h_dir * 0.008, 0.013, 0.011), (t_claw, 0.002, 0.002)], M["claw"], n=4)
    else:
      # LEFT HAND: gaunt gripping fingers
      for f_off, l_mul, r0 in ((0.036, 0.94, 0.014), (0.012, 1.04, 0.015), (-0.012, 0.98, 0.014), (-0.036, 0.84, 0.013)):
        kn = he - h_dir * 0.008 + h_front * f_off
        p1 = he + h_dir * (f_base_len * 0.52 * l_mul) + h_palm * 0.024
        p2 = he + h_dir * (f_base_len * 1.02 * l_mul) + h_palm * 0.058
        shape.tube([(kn, r0 * 1.06, r0 * 0.92), (p1, r0 * 0.88, r0 * 0.82), (p2, r0 * 0.62, r0 * 0.58)], M["skin_pale"], n=5, side=tuple(h_palm))
        shape.tube([(p2, r0 * 0.52, r0 * 0.45), (p2 + h_dir * 0.035 + h_palm * 0.030, 0.003, 0.003)], M["claw"], n=4)

      tag("thumb_l", "hand_l")
      t0 = wr.lerp(he, 0.28) + h_front * 0.028 + h_palm * 0.012
      t1 = t0.lerp(th, 0.56) + h_palm * 0.018
      shape.tube([(t0, 0.020, 0.017), (t1, 0.015, 0.014), (th + h_palm * 0.024, 0.011, 0.010)], M["skin_pale"], n=5)


# --- 5. The Iconic Sack of Bones ("sack" bone) -----------------------------------------------
def add_sack_skull(shape, center, mat_rot, M):
  """Weathered sculpted human skull (his father's) jutting starkly out of the sack tear."""
  at = Matrix.Translation(center) @ mat_rot
  s_rings = (
    (0.026, 0.032, 0.118),
    (0.082, 0.090, 0.096),
    (0.114, 0.112, 0.048),
    (0.118, 0.114, -0.004),
    (0.100, 0.098, -0.054),
    (0.072, 0.080, -0.095),
    (0.058, 0.070, -0.126),
  )
  n = 12
  rings = []
  for rx, ry, z in s_rings:
    rings.append([
      (rx * math.cos(math.tau * (k + 0.5) / n), ry * math.sin(math.tau * (k + 0.5) / n), z)
      for k in range(n)
    ])
  shape.loft(rings, lambda b, s: M["bone_mid"] if b >= 4 else M["bone_light"], caps=(True, True), at=at)
  # Brow ridge on the father's skull (transformed into sack space with `at`)
  for sx in (-1, 1):
    shape.tube([
      (at @ Vector((sx * 0.014, -0.110, 0.024)), 0.012, 0.010),
      (at @ Vector((sx * 0.068, -0.094, 0.036)), 0.014, 0.011),
    ], M["bone_light"], n=4)
  # Carved dark orbital hollows & nose cavity
  for sx in (-0.040, 0.040):
    shape.box((sx - 0.025, -0.118, -0.024), (sx + 0.025, -0.082, 0.022), M["socket"], at=at)
  shape.box((-0.015, -0.112, -0.068), (0.015, -0.080, -0.032), M["socket"], at=at)
  # Jagged upper teeth row (with one missing tooth)
  for tx in (-0.036, -0.018, 0.000, 0.036):
    shape.box((tx - 0.007, -0.084, -0.148), (tx + 0.007, -0.064, -0.116), M["teeth_old"], at=at)


def build_sack_of_bones(shape, tag, M):
  """Heavy lumpy burlap sack hanging from GRIP, bound with rope, patched, with bones & skull jutting out."""
  tag("sack")
  grip = Vector(GRIP)

  n_s = 14
  phis = [math.tau * (k + 0.5) / n_s for k in range(n_s)]
  sack_profile = (
    (0.078, 0.098, 0.088, 0.00, 0.00, 0.000, 0.024),
    (0.026, 0.058, 0.055, 0.00, 0.00, 0.000, 0.014),
    (-0.045, 0.048, 0.048, 0.00, 0.00, 0.000, 0.010),
    (-0.148, 0.125, 0.118, 0.01, 0.01, 0.020, 0.016),
    (-0.305, 0.262, 0.242, 0.02, 0.02, 0.038, 0.010),
    (-0.495, 0.352, 0.326, 0.03, 0.01, 0.050, 0.006),
    (-0.705, 0.370, 0.340, 0.02, -0.01, 0.044, 0.005),
    (-0.885, 0.312, 0.288, 0.01, -0.01, 0.028, 0.004),
    (-0.998, 0.206, 0.186, 0.00, 0.00, 0.014, 0.000),
    (-1.048, 0.085, 0.078, 0.00, 0.00, 0.000, 0.000),
  )
  sack_rings = []
  for idx, (drop, rx, ry, xs, ys, lump, pleat) in enumerate(sack_profile):
    pts = []
    for phi in phis:
      lump_r = lump * (
        0.55 * math.sin(3.0 * phi + idx * 1.15)
        + 0.45 * math.cos(5.0 * phi - idx * 0.85)
      )
      pleat_r = pleat * math.cos(7.0 * phi)
      dr = lump_r + pleat_r
      px = grip.x + xs + (rx + dr) * math.cos(phi)
      py = grip.y + ys + (ry + dr) * math.sin(phi)
      pz = grip.z + drop + (0.016 * math.sin(4.0 * phi) if idx == 0 else 0.0)
      pts.append((px, py, pz))
    sack_rings.append(pts)

  # Clean organic burlap tonal gradient (NO checkerboard!)
  def sack_mat(band, side):
    if band >= 7:
      return M["burlap_dark"]
    if band in (0, 1, 2):
      return M["burlap_light"]
    # Dark interior rip cavity behind protruding skull
    if band in (3, 4) and side in (10, 11, 12):
      return M["socket"]
    # Dried blood soak near lower outer edge
    if band == 6 and side in (7, 8):
      return M["blood"]
    # Upper shoulder sun-faded light burlap; heavy mid belly worn mid burlap
    return M["burlap_light"] if band == 3 else M["burlap_mid"]

  shape.loft(sack_rings, sack_mat, caps=(True, True))

  # Dark inner hollow throat inside the flared burlap mouth
  shape.tube([
    (grip + Vector((0, 0, 0.080)), 0.068, 0.062),
    (grip + Vector((0, 0, 0.015)), 0.042, 0.040),
  ], M["socket"], n=8, side=(1, 0, 0))

  # 3 Thick coils of braided rope cinching the sack neck + knot & tails
  for rz, rr in ((-0.020, 0.064), (-0.052, 0.060), (-0.084, 0.066)):
    r_pts = []
    for k in range(13):
      a = math.tau * k / 12.0
      r_pts.append((grip + Vector((rr * math.cos(a), rr * math.sin(a), rz + 0.006 * math.sin(a * 2))), 0.016, 0.015))
    shape.tube(r_pts, M["rope"], n=5)
  knot = grip + Vector((0.068, -0.032, -0.052))
  shape.tube([(knot + Vector((0, 0, 0.02)), 0.028, 0.024), (knot - Vector((0, 0, 0.02)), 0.026, 0.022)], M["rope"], n=5)
  for dx, dy, drop in ((0.03, -0.04, 0.24), (0.06, 0.01, 0.19)):
    shape.tube([
      (knot, 0.015, 0.014),
      (knot + Vector((dx * 1.4, dy * 1.4, -drop * 0.5)), 0.013, 0.012),
      (knot + Vector((dx * 1.8, dy * 1.8, -drop)), 0.008, 0.008),
    ], M["rope"], n=4)

  # Two asymmetric sewn-on darker burlap patches with coarse pale cross-stitches
  for p_ang_deg, p_z, p_h, p_w in ((-35, -0.60, 0.105, 0.34), (145, -0.52, 0.095, 0.30)):
    patch_rows = []
    for dz in (-p_h, 0.0, p_h):
      row = []
      for dphi in (-p_w, 0.0, p_w):
        ang = math.radians(p_ang_deg) + dphi
        r_p = 0.382 - abs(dz) * 0.14
        row.append((grip.x + 0.03 + r_p * math.cos(ang), grip.y + r_p * math.sin(ang), grip.z + p_z + dz))
      patch_rows.append(row)
    solid_shell(
      shape, patch_rows, 0.014,
      M["burlap_dark"], mat_inner=M["burlap_dark"], mat_edge=M["burlap_mid"],
      inward_dir=lambda p, r, c: Vector((grip.x - p.x, grip.y - p.y, 0.0)).normalized(),
    )
    for dz in (-p_h * 0.72, 0.0, p_h * 0.72):
      r_s = 0.376 - abs(dz) * 0.14
      for ang in (math.radians(p_ang_deg) - p_w, math.radians(p_ang_deg) + p_w):
        p_a = Vector((grip.x + 0.03 + r_s * math.cos(ang - 0.05), grip.y + r_s * math.sin(ang - 0.05), grip.z + p_z + dz))
        p_b = Vector((grip.x + 0.03 + r_s * math.cos(ang + 0.05), grip.y + r_s * math.sin(ang + 0.05), grip.z + p_z + dz + 0.012))
        shape.tube([(p_a, 0.007, 0.007), (p_b, 0.007, 0.007)], M["rope"], n=4)

  # --- PROTRUDING BONES & FATHER'S SKULL JUTTING OUT OF THE SACK! ---
  # 1. Father's skull peeking menacingly out of the upper-front-outer tear
  skull_pos = grip + Vector((0.20, -0.18, -0.34))
  skull_rot = (
    Matrix.Rotation(math.radians(38), 4, "Z")
    @ Matrix.Rotation(math.radians(-18), 4, "X")
    @ Matrix.Rotation(math.radians(-22), 4, "Y")
  )
  add_sack_skull(shape, skull_pos, skull_rot, M)
  # Curled-back jagged burlap rip flaps framing the skull opening (anchored firmly inside sack wall)
  add_tatter(
    shape,
    grip + Vector((0.06, -0.18, -0.22)), grip + Vector((0.22, -0.08, -0.20)),
    grip + Vector((0.07, -0.28, -0.13)), grip + Vector((0.28, -0.14, -0.11)),
    grip + Vector((0.19, -0.28, -0.04)),
    0.014, M["burlap_light"], M["burlap_dark"],
  )

  # 2. Large femur jutting upward-outward from the sack's mouth
  add_long_bone(
    shape,
    grip + Vector((0.06, 0.02, -0.20)),
    grip + Vector((0.30, 0.14, 0.25)),
    0.024, 0.048, 0.054, M["bone_mid"], M["bone_light"], n=6,
  )
  # 3. Second long tibia poking out the upper-front side of the mouth
  add_long_bone(
    shape,
    grip + Vector((-0.02, -0.02, -0.18)),
    grip + Vector((-0.14, -0.24, 0.19)),
    0.020, 0.040, 0.046, M["bone_mid"], M["bone_light"], n=6,
  )
  # 4. Heavy femur bursting diagonally out the outer-side mid-belly tear (+X)
  add_long_bone(
    shape,
    grip + Vector((0.12, 0.04, -0.56)),
    grip + Vector((0.52, 0.15, -0.42)),
    0.026, 0.046, 0.056, M["bone_mid"], M["bone_light"], n=6,
  )
  # 5. Long bone poking out the back-outer side (+Y, +X) for dramatic back silhouette
  add_long_bone(
    shape,
    grip + Vector((0.08, 0.10, -0.46)),
    grip + Vector((0.36, 0.44, -0.22)),
    0.023, 0.042, 0.050, M["bone_dark"], M["bone_light"], n=6,
  )
  # 6. Chunky snapped humerus/rib jutting slightly from lower-front rip (no spider legs!)
  add_long_bone(
    shape,
    grip + Vector((0.08, -0.16, -0.74)),
    grip + Vector((0.28, -0.40, -0.68)),
    0.022, 0.036, 0.046, M["bone_mid"], M["bone_light"], n=6,
  )


def build_body(shape, tag):
  M = make_materials()
  build_head_and_hat(shape, tag, M)
  build_neck_and_torso(shape, tag, M)
  build_lower_body(shape, tag, M)
  build_arms_and_hands(shape, tag, M)
  build_sack_of_bones(shape, tag, M)


def main():
  reset()
  shape = Shape()
  tag = Tags(shape)
  build_body(shape, tag)
  silbon = shape.finish("silbon")
  rig(silbon, "silbon", bones(), tag.ranges())
  audit_scene()
  bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
  print("SAVED BLEND:", BLEND_PATH)


main()
