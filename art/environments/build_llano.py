# Builds the El Llano stage from code: a dry Venezuelan savanna pathway with a
# chapel alcove leading through a wooden ranch archway into El Silbon's open night arena.
# Reuses build_avenue.py's vertex-color Layer system and master materials so it works
# directly with game/models/environments/avenue_import.gd.
# Godot's x is Blender's x and Godot's z is minus Blender's y.
#   blender --background --python art/environments/build_llano.py
import math
import os
import sys

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_avenue as A  # noqa: E402
from build_avenue import (  # noqa: E402
  Layer, box, cable, clump, flat_blob, rng, tube,
)

BLEND_PATH = os.path.join(HERE, "llano.blend")
GLB_PATH = os.path.join(HERE, "..", "..", "game", "models", "environments", "llano.glb")

# Layout constants (Blender coords; Godot Z = -Y)
PATH_START = -4.5
PATH_END = 48.0
PATH_HALF = 6.0

# Chapel alcove on the east (+X) side near the end of the pathway
ALCOVE_Y0 = 29.0
ALCOVE_Y1 = 43.0
ALCOVE_X1 = 16.5
CHAPEL_POS = (13.0, 36.0)

# Arena archway and open circular/16-gon plain
GATE_Y = 49.0
GATE_HALF = 4.3
ARENA_CENTER = (0.0, 80.0)
ARENA_RADIUS = 28.0
ARENA_SIDES = 16

# El Llano nocturnal savanna palette (unconverted linear RGB, matching build_avenue.py)
A.MATERIALS.update({
  "llano_earth": ((0.26, 0.20, 0.13), 0.96, 0.0),
  "dirt_road": ((0.37, 0.27, 0.17), 0.95, 0.0),
  "dirt_dry": ((0.44, 0.34, 0.21), 0.96, 0.0),
  "dirt_dark": ((0.18, 0.13, 0.08), 0.98, 0.0),
  "mud_dry": ((0.22, 0.16, 0.11), 0.92, 0.0),
  "grass_dry": ((0.40, 0.34, 0.15), 0.90, 0.0),
  "grass_dead": ((0.50, 0.42, 0.21), 0.90, 0.0),
  "scrub_olive": ((0.22, 0.26, 0.11), 0.88, 0.0),
  "scrub_dark": ((0.14, 0.19, 0.08), 0.90, 0.0),
  "wood_fence": ((0.33, 0.24, 0.15), 0.96, 0.0),
  "wood_bleached": ((0.48, 0.42, 0.33), 0.96, 0.0),
  "wood_char": ((0.19, 0.14, 0.10), 0.98, 0.0),
  "bark_dry": ((0.25, 0.19, 0.13), 0.98, 0.0),
  "bark_palm": ((0.35, 0.28, 0.19), 0.96, 0.0),
  "frond_dry": ((0.48, 0.38, 0.18), 0.88, 0.0),
  "frond_olive": ((0.28, 0.30, 0.13), 0.88, 0.0),
  "wire_rust": ((0.30, 0.16, 0.10), 0.82, 0.45),
  "bone": ((0.85, 0.81, 0.68), 0.88, 0.0),
  "stone_llano": ((0.42, 0.38, 0.32), 0.94, 0.0),
  "savanna_far": ((0.20, 0.16, 0.11), 1.0, 0.0),
  "ridge_far": ((0.13, 0.14, 0.16), 1.0, 0.0),
})
A.GRIME_NAMES |= {"wood_fence", "wood_bleached", "bark_dry", "bark_palm", "stone_llano"}

# Playable camera volume for backface culling: covers pathway, chapel alcove, and full arena.
A.PLAY_CORNERS = [
  Vector((x, y, z))
  for x in (-7.5, 7.5) for y in (PATH_START, 54.0) for z in (0.2, 8.0)
] + [
  Vector((x, y, z))
  for x in (4.0, ALCOVE_X1 + 1.0) for y in (ALCOVE_Y0 - 1.0, ALCOVE_Y1 + 1.0) for z in (0.2, 7.0)
] + [
  Vector((x, y, z))
  for x in (-ARENA_RADIUS - 2.0, ARENA_RADIUS + 2.0)
  for y in (ARENA_CENTER[1] - ARENA_RADIUS - 2.0, ARENA_CENTER[1] + ARENA_RADIUS + 2.0)
  for z in (0.2, 9.0)
]


def collection():
  result = bpy.data.collections.get("llano")
  if not result:
    result = bpy.data.collections.new("llano")
    bpy.context.scene.collection.children.link(result)
  return result


A.collection = collection

colliders = []


def collide(matrix, size, group="llano"):
  colliders.append((matrix.copy(), Vector(size), group))


def collide_box(center, size, rotation=(0, 0, 0), group="llano"):
  matrix = Matrix.Translation(center) @ Euler(rotation).to_matrix().to_4x4()
  collide(matrix, size, group)


def clear():
  A.clear()
  for obj in list(bpy.data.objects):
    bpy.data.objects.remove(obj, do_unlink=True)
  for mesh in [m for m in bpy.data.meshes if m.users == 0]:
    bpy.data.meshes.remove(mesh)
  colliders.clear()
  rng.seed(5804)
  A.tint_rng.seed(5804)


def road_center_x(y):
  """Gentle organic meander for the dirt track inside the pathway."""
  if y < 2.0:
    return 0.0
  if y > 44.0:
    t = max(0.0, min(1.0, (48.0 - y) / 4.0))
    return t * 0.9 * math.sin(44.0 * 0.11)
  return 0.9 * math.sin((y - 2.0) * 0.11)


def arena_vertices(radius=ARENA_RADIUS):
  """Returns 16 perimeter vertices around ARENA_CENTER, starting at south-east and going CCW."""
  cx, cy = ARENA_CENTER
  pts = []
  for k in range(ARENA_SIDES):
    # Offset by half a step so two vertices symmetrically straddle the south gate (X=0, Y=52)
    angle = -math.pi * 0.5 + (k + 0.5) * (math.tau / ARENA_SIDES)
    pts.append((cx + math.cos(angle) * radius, cy + math.sin(angle) * radius))
  return pts


# --- Reusable Llano props & flora --------------------------------------------------------------

def dry_grass_tuft(layer, position, size=0.65):
  """Sparse dry straw/grass blades for the savanna floor and fence bases."""
  x, y, z = position
  for _ in range(rng.randint(3, 5)):
    angle = rng.random() * math.tau
    lean = Vector((math.cos(angle), math.sin(angle), 0)) * size * rng.uniform(0.35, 0.7)
    side = Vector((-lean.y, lean.x, 0)).normalized() * size * 0.11
    base = Vector((x, y, z)) + lean * rng.random() * 0.35
    h = size * rng.uniform(0.65, 1.15)
    mat = rng.choice(("grass_dry", "grass_dead", "scrub_olive", "grass_dry"))
    layer.add([base - side, base + side, base + lean + Vector((0, 0, h))], [(0, 1, 2)], mat, True)


def dry_scrub(layer, position, size=1.1, blades=7):
  """Low thorny savanna shrub with folded dry-olive blades."""
  x, y, z = position
  for k in range(blades):
    angle = math.tau * (k + rng.random() * 0.45) / blades
    out = Vector((math.cos(angle), math.sin(angle), 0))
    side = Vector((-out.y, out.x, 0))
    length = size * rng.uniform(0.65, 1.15)
    rise = rng.uniform(0.35, 0.75)
    base = Vector((x, y, z))
    mid = base + out * length * 0.5 + Vector((0, 0, length * rise))
    tip = base + out * length + Vector((0, 0, length * rise * 0.35))
    w = size * 0.16
    verts = [base, mid + side * w, tip, mid - side * w, mid + Vector((0, 0, -w * 0.45))]
    mat = rng.choice(("scrub_olive", "scrub_dark", "grass_dry", "frond_olive"))
    layer.add(verts, [(0, 1, 4), (1, 2, 4), (2, 3, 4), (3, 0, 4)], mat, True)


def scattered_bones(layer, center, spread_x, spread_y, count=6):
  """Bleached bones scattered in the dirt — folklore foreshadowing of El Silbon."""
  cx, cy = center
  for _ in range(count):
    x = cx + rng.uniform(-spread_x, spread_x)
    y = cy + rng.uniform(-spread_y, spread_y)
    ang = rng.random() * math.tau
    length = rng.uniform(0.28, 0.65)
    r = rng.uniform(0.024, 0.042)
    dx, dy = math.cos(ang) * length * 0.5, math.sin(ang) * length * 0.5
    tube(layer, [((x - dx, y - dy, 0.03), r * 1.25), ((x, y, 0.035), r * 0.8), ((x + dx, y + dy, 0.03), r * 1.25)], "bone", n=5)


def fence_segment(layer, p0, p1, post_spacing=2.8, height=1.35, add_col=False, col_height=4.0):
  """Weathered wooden corral fence with sagging barbed wire & rough rails."""
  v0 = Vector((p0[0], p0[1], 0.0))
  v1 = Vector((p1[0], p1[1], 0.0))
  diff = v1 - v0
  length = diff.length
  if length < 0.2:
    return
  yaw = math.atan2(diff.y, diff.x)
  steps = max(1, int(round(length / post_spacing)))
  posts = []
  for i in range(steps + 1):
    t = i / steps
    p = v0.lerp(v1, t)
    tilt_x = rng.uniform(-0.09, 0.09)
    tilt_y = rng.uniform(-0.09, 0.09)
    h = height * rng.uniform(0.88, 1.15)
    r_bot = rng.uniform(0.085, 0.115)
    r_top = r_bot * rng.uniform(0.7, 0.88)
    top = p + Vector((math.sin(tilt_x) * h, math.sin(tilt_y) * h, h))
    mat = rng.choice(("wood_fence", "wood_fence", "wood_bleached", "wood_old"))
    tube(layer, [((p.x, p.y, -0.05), r_bot), ((p.x * 0.5 + top.x * 0.5, p.y * 0.5 + top.y * 0.5, h * 0.5), (r_bot + r_top) * 0.5), ((top.x, top.y, top.z), r_top)], mat, n=6)
    posts.append((p, top))

  for i in range(len(posts) - 1):
    a_base, a_top = posts[i]
    b_base, b_top = posts[i + 1]
    # Top weathered wooden rail (most spans) + sagging rusted barbed wire strands
    if rng.random() < 0.72:
      z_rail = height * rng.uniform(0.76, 0.86)
      pa = a_base.lerp(a_top, z_rail / max(0.5, a_top.z))
      pb = b_base.lerp(b_top, z_rail / max(0.5, b_top.z))
      tube(layer, [((pa.x, pa.y, pa.z), 0.048), ((pb.x, pb.y, pb.z), 0.044)], rng.choice(("wood_fence", "wood_bleached")), n=5)
    for frac in (0.32, 0.58, 0.84):
      if rng.random() < 0.15:
        continue
      pa = a_base.lerp(a_top, frac)
      pb = b_base.lerp(b_top, frac)
      # Sagging rusted wire
      pts = []
      sag = rng.uniform(0.06, 0.16)
      for s in range(5):
        u = s / 4.0
        pt = pa.lerp(pb, u) - Vector((0, 0, 4.0 * sag * u * (1.0 - u)))
        pts.append((tuple(pt), 0.014))
      tube(layer, pts, "wire_rust", n=3)

  if add_col:
    mid = (v0 + v1) * 0.5
    collide_box((mid.x, mid.y, col_height * 0.5), (length + 0.35, 0.55, col_height), (0, 0, yaw), "bounds")


def llano_palm(layer, x, y, height=9.5, lean_dir=None, dry_ratio=0.7):
  """Venezuelan llanero palm (palma llanera): slender curved trunk + radiating dry fronds."""
  if lean_dir is None:
    ang = rng.random() * math.tau
    lean_dir = Vector((math.cos(ang), math.sin(ang), 0.0))
  else:
    lean_dir = Vector((lean_dir[0], lean_dir[1], 0.0)).normalized()
  lean_amt = rng.uniform(0.7, 2.1)
  segs = 7
  path = []
  for i in range(segs + 1):
    t = i / segs
    curve = (t ** 1.65) * lean_amt
    wobble = math.sin(t * math.pi * 2.0) * 0.12
    px = x + lean_dir.x * curve - lean_dir.y * wobble
    py = y + lean_dir.y * curve + lean_dir.x * wobble
    pz = -0.15 + t * (height + 0.15)
    rad = 0.28 * (1.0 - t * 0.56) + (0.04 if i == 0 else 0.0)
    path.append(((px, py, pz), rad))
  tube(layer, path, rng.choice(("bark_palm", "wood_bleached", "bark_dry")), n=7)

  crown = Vector(path[-1][0])
  # Small fibrous bulb at the crown
  clump(layer, crown - Vector((0, 0, 0.15)), (0.34, 0.34, 0.42), "wood_char", jitter=0.18)

  # Radiating arched palm fronds (mix of dry golden-brown and muted dark olive)
  fronds = rng.randint(8, 11)
  for k in range(fronds):
    ang = math.tau * (k + rng.uniform(-0.2, 0.2)) / fronds
    out = Vector((math.cos(ang), math.sin(ang), 0.0))
    side = Vector((-out.y, out.x, 0.0))
    drooping = k % 3 == 0
    length = rng.uniform(2.3, 3.5) * (0.85 if drooping else 1.0)
    lift = rng.uniform(-0.35, 0.25) if drooping else rng.uniform(0.55, 1.35)
    drop = rng.uniform(1.6, 2.6) if drooping else rng.uniform(0.7, 1.5)
    mat = "frond_dry" if rng.random() < dry_ratio else "frond_olive"
    # 4-segment arched spine with V-folded frond leaflets
    p0 = crown + out * 0.15
    p1 = crown + out * (length * 0.38) + Vector((0, 0, lift))
    p2 = crown + out * (length * 0.74) + Vector((0, 0, lift * 0.35 - drop * 0.35))
    p3 = crown + out * length + Vector((0, 0, -drop))
    w1 = length * 0.19
    w2 = length * 0.15
    verts = [
      p0,
      p1 + side * w1 - Vector((0, 0, 0.16)),
      p1,
      p1 - side * w1 - Vector((0, 0, 0.16)),
      p2 + side * w2 - Vector((0, 0, 0.24)),
      p2,
      p2 - side * w2 - Vector((0, 0, 0.24)),
      p3,
    ]
    faces = [
      (0, 1, 2), (0, 2, 3),
      (2, 1, 4), (2, 4, 5),
      (2, 5, 6), (2, 6, 3),
      (5, 4, 7), (5, 7, 6),
    ]
    layer.add(verts, faces, mat, True)


def twisted_tree(layer, x, y, height=6.5, spread=3.8, dead=True):
  """Gnarled llanero tree (chaparro / samán seco) with crooked branches reaching the night sky."""
  lean_x = rng.uniform(-0.8, 0.8)
  lean_y = rng.uniform(-0.8, 0.8)
  base_r = rng.uniform(0.32, 0.48)
  mid_z = height * 0.48
  fork_z = height * 0.62
  p0 = Vector((x, y, -0.15))
  p1 = Vector((x + lean_x * 0.35, y + lean_y * 0.35, mid_z * 0.5))
  p2 = Vector((x + lean_x * 0.85, y + lean_y * 0.85, mid_z))
  p3 = Vector((x + lean_x, y + lean_y, fork_z))
  bark = rng.choice(("bark_dry", "wood_char", "bark"))
  tube(layer, [(tuple(p0), base_r * 1.25), (tuple(p1), base_r * 0.88), (tuple(p2), base_r * 0.72), (tuple(p3), base_r * 0.56)], bark, n=7)

  # Exposed roots gripping the dry soil
  for k in range(4):
    ang = k * math.pi * 0.5 + rng.uniform(-0.35, 0.35)
    out = Vector((math.cos(ang), math.sin(ang), 0.0))
    tube(layer, [((x + out.x * 0.2, y + out.y * 0.2, 0.45), base_r * 0.4), ((x + out.x * 1.1, y + out.y * 1.1, -0.05), 0.07)], bark, n=5)

  # 4-5 gnarled primary limbs + crooked twigs
  limbs = rng.randint(4, 6)
  for k in range(limbs):
    ang = math.tau * (k + rng.uniform(-0.22, 0.22)) / limbs
    out = Vector((math.cos(ang), math.sin(ang), 0.0))
    limb_len = spread * rng.uniform(0.7, 1.15)
    rise = height * rng.uniform(0.28, 0.52)
    b0 = p2.lerp(p3, rng.uniform(0.55, 1.0))
    b1 = b0 + out * (limb_len * 0.48) + Vector((0, 0, rise * 0.55))
    b2 = b0 + out * limb_len + Vector((rng.uniform(-0.4, 0.4), rng.uniform(-0.4, 0.4), rise))
    tube(layer, [(tuple(b0), base_r * 0.42), (tuple(b1), base_r * 0.24), (tuple(b2), 0.06)], bark, n=5)
    # Forked sub-branch
    sub_ang = ang + rng.choice((-0.65, 0.65))
    sub_out = Vector((math.cos(sub_ang), math.sin(sub_ang), 0.0))
    b3 = b1 + sub_out * (limb_len * 0.48) + Vector((0, 0, rise * 0.45))
    tube(layer, [(tuple(b1), base_r * 0.2), (tuple(b3), 0.045)], bark, n=4)
    if not dead and rng.random() < 0.7:
      clump(layer, b2 + Vector((0, 0, 0.25)), (rng.uniform(0.9, 1.5), rng.uniform(0.9, 1.5), rng.uniform(0.5, 0.85)), rng.choice(("scrub_dark", "scrub_olive")), jitter=0.28)


def termite_mound(layer, x, y, height=1.1, radius=0.65):
  """Llanero earth mound / weathered termite hill (comejen / bachaquero) outside the path."""
  tube(layer, [
    ((x, y, -0.05), radius),
    ((x + rng.uniform(-0.08, 0.08), y + rng.uniform(-0.08, 0.08), height * 0.45), radius * 0.68),
    ((x + rng.uniform(-0.1, 0.1), y + rng.uniform(-0.1, 0.1), height * 0.82), radius * 0.36),
    ((x, y, height), radius * 0.12),
  ], rng.choice(("dirt_dry", "llano_earth", "dirt_road")), n=7)


def wagon_wheel(layer, position, rotation):
  """Broken wooden cart wheel leaning against a corral post."""
  layer.place(position, rotation)
  radius = 0.68
  segs = 10
  for k in range(segs):
    a0 = math.tau * k / segs
    a1 = math.tau * (k + 1) / segs
    p0 = (math.cos(a0) * radius, 0.0, math.sin(a0) * radius)
    p1 = (math.cos(a1) * radius, 0.0, math.sin(a1) * radius)
    tube(layer, [(p0, 0.055), (p1, 0.055)], "wood_fence", n=5)
  for k in range(8):
    ang = math.tau * k / 8
    tube(layer, [((0, 0, 0), 0.032), ((math.cos(ang) * (radius - 0.03), 0.0, math.sin(ang) * (radius - 0.03)), 0.025)], "wood_bleached", n=4)
  tube(layer, [((0, -0.12, 0), 0.11), ((0, 0.12, 0), 0.11)], "wood_char", n=6)
  layer.reset()


def lantern_post(layer, x, y, yaw=0.0):
  """Rustic crooked wooden post with a hanging rusted iron lantern frame."""
  layer.place((x, y, 0.0), (0, 0, yaw))
  tube(layer, [((0, 0, -0.05), 0.11), ((0.06, 0.0, 1.5), 0.09), ((0.12, 0.0, 2.75), 0.075)], "wood_fence", n=6)
  tube(layer, [((0.1, 0.0, 2.55), 0.055), ((0.85, 0.0, 2.68), 0.045)], "wood_fence", n=5)
  tube(layer, [((0.1, 0.0, 2.05), 0.04), ((0.55, 0.0, 2.62), 0.035)], "wood_fence", n=4)
  # Rusted lantern housing (actual light lives in llano.tscn)
  tube(layer, [((0.76, 0.0, 2.65), 0.015), ((0.76, 0.0, 2.38), 0.015)], "wire_rust", n=4)
  box(layer, (0.76, 0.0, 2.26), (0.22, 0.22, 0.24), "iron")
  box(layer, (0.76, 0.0, 2.26), (0.16, 0.16, 0.16), "bone")
  box(layer, (0.76, 0.0, 2.40), (0.28, 0.28, 0.06), "rust")
  layer.reset()


# --- Stage builders ----------------------------------------------------------------------------

def build_ground():
  layer = Layer("llano_ground")
  # Single continuous walkable ground collider covering pathway + alcove + entire arena.
  collide_box((0.0, 52.0, -0.35), (72.0, 124.0, 0.7), group="ground")

  # Playable ground grid with subtle organic flat-shaded facets (z=0.0 across entire playable zone)
  box(layer, (0.0, 52.0, -0.35), (84.0, 136.0, 0.7), "llano_earth")

  # Continuous ribbon dirt road along the pathway (no overlapping seams or horizontal slats)
  road_steps = 26
  y_start = PATH_START + 0.2
  y_end = ARENA_CENTER[1] - ARENA_RADIUS + 4.5
  road_verts = []
  rut_l_verts = []
  rut_r_verts = []
  for i in range(road_steps + 1):
    t = i / road_steps
    y = y_start + t * (y_end - y_start)
    cx = road_center_x(y)
    half_w = 2.65 + 0.25 * math.sin(y * 0.23)
    road_verts.append((cx - half_w, y, 0.008))
    road_verts.append((cx + half_w, y, 0.008))
    rut_l_verts.append((cx - 1.35, y, 0.014))
    rut_l_verts.append((cx - 0.85, y, 0.014))
    rut_r_verts.append((cx + 0.85, y, 0.014))
    rut_r_verts.append((cx + 1.35, y, 0.014))
  strip_faces = [(i * 2, i * 2 + 1, (i + 1) * 2 + 1, (i + 1) * 2) for i in range(road_steps)]
  layer.add(road_verts, strip_faces, "dirt_road", True)
  layer.add(rut_l_verts, strip_faces, "dirt_dark", True)
  layer.add(rut_r_verts, strip_faces, "dirt_dark", True)

  # Side trail branching smoothly into the Chapel Alcove (+X at Y=36)
  layer.add([
    (1.8, 33.8, 0.011), (11.5, 33.6, 0.011), (11.5, 38.4, 0.011), (1.8, 38.2, 0.011),
  ], [(0, 1, 2, 3)], "dirt_road", True)
  flat_blob(layer, (12.2, 36.0), (4.6, 5.2), "dirt_dry", 0.014, points=10)
  # Weathered flagstone apron right under & in front of the chapel (X=10..15, Y=33.5..38.5)
  for ix in range(4):
    for iy in range(4):
      sx = 10.2 + ix * 1.15 + rng.uniform(-0.08, 0.08)
      sy = 34.2 + iy * 1.15 + rng.uniform(-0.08, 0.08)
      box(layer, (sx, sy, 0.02), (0.95, 0.95, 0.03), rng.choice(("stone_llano", "dirt_dry", "concrete_stain")), (0, 0, rng.uniform(-0.08, 0.08)))

  # Open arena floor: broad dusty clearing with natural earth variation (no obstacles in the middle)
  flat_blob(layer, ARENA_CENTER, (ARENA_RADIUS - 1.5, ARENA_RADIUS - 1.5), "dirt_road", 0.01, points=16)
  for _ in range(34):
    ang = rng.random() * math.tau
    dist = rng.uniform(0.0, ARENA_RADIUS - 4.0)
    px = ARENA_CENTER[0] + math.cos(ang) * dist
    py = ARENA_CENTER[1] + math.sin(ang) * dist
    mat = rng.choice(("dirt_dry", "dirt_dark", "mud_dry", "llano_earth"))
    flat_blob(layer, (px, py), (rng.uniform(2.2, 5.5), rng.uniform(2.0, 5.0)), mat, 0.015 + rng.uniform(0.0, 0.006), points=8)

  # Dry cracked soil lines across pathway and arena
  for _ in range(40):
    if rng.random() < 0.45:
      px = rng.uniform(-4.5, 4.5)
      py = rng.uniform(0.0, 48.0)
    else:
      ang = rng.random() * math.tau
      r = rng.uniform(2.0, ARENA_RADIUS - 3.0)
      px = ARENA_CENTER[0] + math.cos(ang) * r
      py = ARENA_CENTER[1] + math.sin(ang) * r
    ang = rng.random() * math.tau
    for _ in range(rng.randint(2, 4)):
      seg = rng.uniform(0.5, 1.3)
      nx = px + math.cos(ang) * seg
      ny = py + math.sin(ang) * seg
      box(layer, ((px + nx) * 0.5, (py + ny) * 0.5, 0.022), (seg + 0.05, 0.06, 0.01), "dirt_dark", (0, 0, ang))
      px, py = nx, ny
      ang += rng.uniform(-0.75, 0.75)

  # Subtle exterior earth banks outside the pathway & arena fences so edges feel organic
  for side in (-1, 1):
    for k in range(11):
      py = -2.0 + k * 4.8
      if side > 0 and ALCOVE_Y0 - 2.0 < py < ALCOVE_Y1 + 2.0:
        continue
      clump(layer, (side * rng.uniform(9.0, 15.0), py, -0.35), (rng.uniform(3.5, 6.0), rng.uniform(3.5, 6.0), rng.uniform(0.7, 1.4)), rng.choice(("llano_earth", "dirt_dark")), jitter=0.25)

  verts = arena_vertices(ARENA_RADIUS + 4.5)
  for i, (vx, vy) in enumerate(verts):
    if vy < 55.0 and abs(vx) < 9.0:
      continue
    clump(layer, (vx, vy, -0.4), (rng.uniform(4.5, 8.0), rng.uniform(4.5, 8.0), rng.uniform(0.8, 1.8)), rng.choice(("llano_earth", "dirt_dark")), jitter=0.25)

  layer.build()


def build_fences_and_gate():
  layer = Layer("llano_fences")

  # Back threshold closing the pathway entry from the avenue (Y = PATH_START)
  fence_segment(layer, (-PATH_HALF, PATH_START), (PATH_HALF, PATH_START), post_spacing=2.4, height=1.5, add_col=True)
  # Crumbling low masonry pillars marking the transition from Caracas outskirts to El Llano
  for side in (-1, 1):
    px = side * 4.8
    box(layer, (px, PATH_START + 0.8, 0.95), (1.1, 1.1, 1.9), "stone_llano")
    box(layer, (px, PATH_START + 0.8, 1.96), (1.25, 1.25, 0.16), "concrete_grey")
    collide_box((px, PATH_START + 0.8, 1.1), (1.2, 1.2, 2.2), group="bounds")

  # Pathway west (-X) fence running straight to the arena archway
  fence_segment(layer, (-PATH_HALF, PATH_START), (-PATH_HALF, PATH_END), post_spacing=2.8, height=1.35, add_col=True)

  # Pathway east (+X) fence split around the Chapel Alcove
  fence_segment(layer, (PATH_HALF, PATH_START), (PATH_HALF, ALCOVE_Y0), post_spacing=2.8, height=1.35, add_col=True)
  fence_segment(layer, (PATH_HALF, ALCOVE_Y0), (ALCOVE_X1, ALCOVE_Y0), post_spacing=2.6, height=1.35, add_col=True)
  fence_segment(layer, (ALCOVE_X1, ALCOVE_Y0), (ALCOVE_X1, ALCOVE_Y1), post_spacing=2.8, height=1.40, add_col=True)
  fence_segment(layer, (ALCOVE_X1, ALCOVE_Y1), (PATH_HALF, ALCOVE_Y1), post_spacing=2.6, height=1.35, add_col=True)
  fence_segment(layer, (PATH_HALF, ALCOVE_Y1), (PATH_HALF, PATH_END), post_spacing=2.5, height=1.35, add_col=True)

  # Iconic ranch archway (talanquera) at the entrance to El Silbon's Arena (Y = GATE_Y)
  for side in (-1, 1):
    gx = side * GATE_HALF
    # Main heavy rough-hewn upright timber
    tube(layer, [
      ((gx, GATE_Y, -0.1), 0.28),
      ((gx + side * 0.05, GATE_Y, 2.6), 0.23),
      ((gx + side * 0.08, GATE_Y, 5.15), 0.19),
    ], "wood_fence", n=7)
    # Angled buttress strut
    tube(layer, [
      ((gx + side * 1.15, GATE_Y - 0.15, -0.05), 0.14),
      ((gx + side * 0.1, GATE_Y, 2.55), 0.12),
    ], "wood_bleached", n=6)
    # Diagonal knee brace under the header beam
    tube(layer, [
      ((gx, GATE_Y, 3.35), 0.10),
      ((gx - side * 1.15, GATE_Y, 4.65), 0.09),
    ], "wood_fence", n=5)
    # Post collider
    collide_box((gx, GATE_Y, 2.5), (0.75, 0.75, 5.0), group="bounds")

  # Overhead timber crossbeam (high at Z=4.7m so third-person camera clears cleanly)
  tube(layer, [
    ((-GATE_HALF - 0.75, GATE_Y, 4.65), 0.18),
    ((0.0, GATE_Y + 0.04, 4.78), 0.20),
    ((GATE_HALF + 0.75, GATE_Y, 4.65), 0.18),
  ], "wood_bleached", n=7)
  # Secondary weathered plank & hanging skull/bones omen on the ranch arch
  box(layer, (0.0, GATE_Y - 0.16, 4.35), (4.6, 0.08, 0.36), "wood_fence", (0.05, 0.02, 0.0))
  # Stylized bleached bull skull emblem mounted at center of crossbeam
  clump(layer, (0.0, GATE_Y - 0.28, 4.32), (0.28, 0.18, 0.34), "bone", jitter=0.1)
  for side in (-1, 1):
    tube(layer, [
      ((side * 0.18, GATE_Y - 0.28, 4.48), 0.055),
      ((side * 0.52, GATE_Y - 0.35, 4.65), 0.038),
      ((side * 0.72, GATE_Y - 0.30, 4.92), 0.018),
    ], "bone", n=5)
    # Short connecting fence from pathway wall to archway post
    fence_segment(layer, (side * PATH_HALF, PATH_END), (side * GATE_HALF, GATE_Y), post_spacing=1.8, height=1.4, add_col=True)

  # Open Arena 16-sided natural perimeter fence (with the south segment open to the archway)
  verts = arena_vertices(ARENA_RADIUS)
  # Connect archway posts cleanly to the two south arena vertices (verts[0] is SE, verts[-1] is SW)
  fence_segment(layer, (GATE_HALF, GATE_Y), verts[0], post_spacing=2.6, height=1.4, add_col=True)
  fence_segment(layer, (-GATE_HALF, GATE_Y), verts[-1], post_spacing=2.6, height=1.4, add_col=True)

  # Close the remaining 15 segments around the arena
  for k in range(ARENA_SIDES - 1):
    fence_segment(layer, verts[k], verts[k + 1], post_spacing=2.9, height=1.42, add_col=True)

  # Lantern posts: one welcoming at the pathway start, one illuminating the chapel alcove, two flanking the gate
  lantern_post(layer, -4.6, 5.0, yaw=-0.2)
  lantern_post(layer, 9.2, 32.5, yaw=2.1)
  lantern_post(layer, -5.2, 46.8, yaw=-0.3)
  lantern_post(layer, 5.2, 46.8, yaw=3.4)

  # Wooden rustic bench inside the chapel alcove
  layer.place((10.8, 40.8, 0.0), (0, 0, -0.15))
  box(layer, (0, 0, 0.44), (1.9, 0.48, 0.07), "wood_fence")
  box(layer, (0, 0.22, 0.82), (1.9, 0.06, 0.34), "wood_bleached", (0.14, 0, 0))
  for sx in (-0.78, 0.78):
    box(layer, (sx, 0, 0.22), (0.09, 0.44, 0.44), "wood_char")
    box(layer, (sx, 0.2, 0.56), (0.08, 0.08, 0.64), "wood_char")
  layer.reset()
  collide_box((10.8, 40.8, 0.45), (1.95, 0.65, 0.9), (0, 0, -0.15), "props")

  layer.build()


def build_vegetation_and_props():
  layer = Layer("llano_flora")

  # Pathway framing: dry palms, twisted trees, termite mounds & scrub outside the corridor
  pathway_trees = [
    # West side (-X)
    (-8.8, 4.0, "palm", 9.8),
    (-9.5, 13.0, "tree", 6.8),
    (-8.4, 22.0, "palm", 10.6),
    (-10.2, 31.5, "tree", 7.4),
    (-8.5, 40.5, "palm", 9.2),
    (-9.8, 47.0, "tree", 6.5),
    # East side (+X), stepping wide around the chapel alcove
    (8.6, 7.5, "tree", 6.6),
    (9.4, 17.5, "palm", 10.2),
    (8.5, 25.5, "tree", 5.8),
    # Shading behind/beside the chapel alcove
    (18.6, 31.5, "palm", 10.8),
    (18.8, 39.8, "tree", 7.6),
    (13.5, 45.2, "palm", 9.4),
    (9.5, 47.2, "tree", 6.4),
  ]
  for x, y, kind, h in pathway_trees:
    if kind == "palm":
      llano_palm(layer, x, y, height=h, lean_dir=(-x * 0.15, 0.3), dry_ratio=0.72)
    else:
      twisted_tree(layer, x, y, height=h, spread=3.5, dead=(rng.random() < 0.72))

  # Arena natural border ring: alternating dry palms and twisted trees just outside the corral fence
  cx, cy = ARENA_CENTER
  ring_count = 22
  for k in range(ring_count):
    ang = -math.pi * 0.5 + (k + 0.5) * (math.tau / ring_count)
    # Leave the south entrance archway open
    if abs(math.cos(ang)) < 0.34 and math.sin(ang) < 0.0:
      continue
    r = ARENA_RADIUS + rng.uniform(1.6, 5.2)
    px = cx + math.cos(ang) * r
    py = cy + math.sin(ang) * r
    if k % 2 == 0:
      # Dry palm leaning slightly inward or wind-bent for dramatic silhouette against moonlit sky
      lean = (-math.cos(ang) * 0.4 + 0.5, -math.sin(ang) * 0.4 + 0.2)
      llano_palm(layer, px, py, height=rng.uniform(8.8, 12.8), lean_dir=lean, dry_ratio=0.78)
    else:
      twisted_tree(layer, px, py, height=rng.uniform(6.0, 8.8), spread=rng.uniform(3.4, 4.8), dead=(rng.random() < 0.8))

  # Second outer ring of sparser palms/trees for depth behind the fence
  for k in range(16):
    ang = math.tau * (k + rng.uniform(0.0, 0.6)) / 16
    if abs(math.cos(ang)) < 0.25 and math.sin(ang) < 0.0:
      continue
    r = ARENA_RADIUS + rng.uniform(8.5, 16.0)
    px = cx + math.cos(ang) * r
    py = cy + math.sin(ang) * r
    if rng.random() < 0.62:
      llano_palm(layer, px, py, height=rng.uniform(9.5, 14.0), dry_ratio=0.85)
    else:
      twisted_tree(layer, px, py, height=rng.uniform(6.5, 9.5), spread=4.5, dead=True)

  # Low scrub & dry grass hugging the pathway edges and fence bases
  for _ in range(110):
    py = rng.uniform(PATH_START + 1.0, PATH_END)
    side = rng.choice((-1, 1))
    if side > 0 and ALCOVE_Y0 < py < ALCOVE_Y1:
      px = rng.uniform(ALCOVE_X1 - 1.2, ALCOVE_X1 + 2.5)
    else:
      px = side * rng.uniform(PATH_HALF - 1.4, PATH_HALF + 2.2)
    if rng.random() < 0.35:
      dry_scrub(layer, (px, py, 0.0), rng.uniform(0.7, 1.35))
    else:
      dry_grass_tuft(layer, (px, py, 0.0), rng.uniform(0.45, 0.95))

  # Sparse short grass tufts along road edges (strictly decorative, zero collision)
  for _ in range(55):
    py = rng.uniform(0.0, 48.0)
    cx_road = road_center_x(py)
    px = cx_road + rng.choice((-1, 1)) * rng.uniform(2.6, 4.6)
    dry_grass_tuft(layer, (px, py, 0.0), rng.uniform(0.3, 0.55))

  # Arena perimeter scrub, grass tufts, termite mounds & weathered props (strictly along r >= 25m)
  for k in range(95):
    ang = rng.random() * math.tau
    if abs(math.cos(ang)) < 0.22 and math.sin(ang) < -0.8:
      continue
    r = rng.uniform(ARENA_RADIUS - 2.2, ARENA_RADIUS + 3.5)
    px = cx + math.cos(ang) * r
    py = cy + math.sin(ang) * r
    if k % 3 == 0:
      dry_scrub(layer, (px, py, 0.0), rng.uniform(0.85, 1.5))
    else:
      dry_grass_tuft(layer, (px, py, 0.0), rng.uniform(0.5, 1.05))

  # A few sparse dry tufts scattered in the arena floor for ground scale reading
  for _ in range(36):
    ang = rng.random() * math.tau
    r = rng.uniform(6.0, ARENA_RADIUS - 4.0)
    dry_grass_tuft(layer, (cx + math.cos(ang) * r, cy + math.sin(ang) * r, 0.0), rng.uniform(0.28, 0.52))

  # Termite mounds & rocks outside the fences
  for pos in (
    (-7.6, 17.5), (7.8, 12.0), (15.5, 27.5), (-7.8, 35.0),
    (-22.0, 62.0), (23.5, 65.0), (-26.5, 95.0), (25.0, 98.0), (6.0, 109.5),
  ):
    termite_mound(layer, pos[0], pos[1], height=rng.uniform(0.95, 1.6), radius=rng.uniform(0.55, 0.85))

  # Broken wagon wheel & fallen dead log tucked right against the arena fence
  wagon_wheel(layer, (-19.5, 60.8, 0.65), (0.28, 0.0, 0.72))
  wagon_wheel(layer, (23.8, 92.5, 0.62), (-0.25, 0.0, -0.55))
  tube(layer, [((16.5, 58.2, 0.24), 0.28), ((19.8, 60.1, 0.22), 0.24), ((22.4, 62.0, 0.16), 0.16)], "wood_bleached", n=6)

  # Lore detail: scattered bleached bones leading up to the ranch archway and inside the arena rim
  scattered_bones(layer, (0.0, 44.0), 3.6, 3.0, count=10)
  scattered_bones(layer, (0.0, 52.0), 4.2, 2.5, count=12)
  scattered_bones(layer, (0.0, 76.0), 6.0, 5.0, count=14)
  scattered_bones(layer, (-14.0, 84.0), 4.0, 4.0, count=8)
  scattered_bones(layer, (14.0, 86.0), 4.0, 4.0, count=8)

  layer.build()


def build_backdrop():
  """Distant vast savanna horizon, low morichal ridges, and far palm silhouettes.
  Named backdrop_llano so avenue_import.gd disables shadow casting on it."""
  layer = Layer("backdrop_llano")

  # Vast flat dark savanna horizon ground at z = -0.012 (above -0.02 so face culler keeps it!)
  # Subdivided into a clean 12x12 faceted savanna plain extending +/-260 m around El Llano.
  cx, cy = ARENA_CENTER
  grid_n = 12
  span = 520.0
  verts = []
  for gy in range(grid_n + 1):
    for gx in range(grid_n + 1):
      px = cx - span * 0.5 + gx * span / grid_n
      py = cy - span * 0.5 + gy * span / grid_n
      # Keep inner playable footprint flat at -0.012; gentle low savanna undulation far out
      dist = math.hypot(px - cx, py - cy)
      pz = -0.012 if dist < 68.0 else -0.012 + min(1.0, (dist - 68.0) / 80.0) * (1.2 + 0.8 * math.sin(px * 0.04) * math.cos(py * 0.04))
      verts.append((px, py, pz))
  for gy in range(grid_n):
    for gx in range(grid_n):
      a = gy * (grid_n + 1) + gx
      b = a + 1
      c = a + grid_n + 2
      d = a + grid_n + 1
      mat = "savanna_far" if (gx + gy) % 2 == 0 else "llano_earth"
      layer.add([verts[a], verts[b], verts[c], verts[d]], [(0, 1, 2, 3)], mat, True)

  # Low undulating distant horizon ridges around the perimeter (r = 125..235 m)
  segs = 48
  inner_r = 125.0
  outer_r = 235.0
  ridge_verts = []
  for i in range(segs):
    ang = math.tau * i / segs
    ca, sa = math.cos(ang), math.sin(ang)
    ridge_verts.append((cx + ca * inner_r, cy + sa * inner_r, 0.0))
    wave = 7.0 + 4.5 * math.sin(ang * 3.0 + 0.5) + 2.5 * math.cos(ang * 7.0) + rng.uniform(-1.0, 1.5)
    ridge_verts.append((cx + ca * outer_r, cy + sa * outer_r, max(2.5, wave)))
  ridge_faces = []
  for i in range(segs):
    j = (i + 1) % segs
    ridge_faces.append((i * 2, j * 2, j * 2 + 1, i * 2 + 1))
  layer.add(ridge_verts, ridge_faces, "ridge_far", True)

  # Distant palm & dead tree silhouettes dotting the dark plains
  for _ in range(38):
    ang = rng.random() * math.tau
    r = rng.uniform(52.0, 125.0)
    px = cx + math.cos(ang) * r
    py = cy + math.sin(ang) * r
    # Keep clear of the pathway corridor
    if abs(px) < 20.0 and -20.0 < py < 56.0:
      continue
    if rng.random() < 0.65:
      llano_palm(layer, px, py, height=rng.uniform(10.0, 16.0), dry_ratio=0.9)
    else:
      twisted_tree(layer, px, py, height=rng.uniform(7.0, 11.0), spread=5.0, dead=True)

  layer.build()


def build_colliders():
  # Godot converts meshes ending in -colonly into StaticBody3D colliders without rendering them.
  groups = {}
  for matrix, size, name in colliders:
    groups.setdefault(name, []).append((matrix, size))
  for name, boxes in groups.items():
    verts = []
    faces = []
    for matrix, size in boxes:
      half = size / 2.0
      offset = len(verts)
      verts.extend(
        matrix @ Vector((sx * half.x, sy * half.y, sz * half.z))
        for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)
      )
      faces.extend(tuple(i + offset for i in face) for face in A.BOX_FACES)
    mesh = bpy.data.meshes.new(f"llano_{name}_collision")
    mesh.from_pydata([tuple(v) for v in verts], [], faces)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(f"llano_{name}_collision-colonly", mesh)
    obj.display_type = "WIRE"
    obj.hide_render = True
    collection().objects.link(obj)


def finish():
  bpy.ops.wm.save_as_mainfile(filepath=BLEND_PATH)
  os.makedirs(os.path.dirname(GLB_PATH), exist_ok=True)
  bpy.ops.export_scene.gltf(filepath=GLB_PATH, export_format="GLB")
  print("EXPORTED:", GLB_PATH)


STAGES = [
  clear,
  build_ground,
  build_fences_and_gate,
  build_vegetation_and_props,
  build_backdrop,
  build_colliders,
  finish,
]

if __name__ == "__main__":
  for stage in STAGES:
    stage()
