#include "vfx_helper.hpp"

#include <godot_cpp/classes/callback_tweener.hpp>
#include <godot_cpp/classes/cpu_particles3d.hpp>
#include <godot_cpp/classes/curve.hpp>
#include <godot_cpp/classes/cylinder_mesh.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include <godot_cpp/classes/interval_tweener.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/scene_tree_timer.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/torus_mesh.hpp>
#include <godot_cpp/classes/tween.hpp>
#include <godot_cpp/classes/window.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <string>

#include <array.hpp>
#include <map.hpp>

using namespace godot;

namespace
{
constexpr float PI = static_cast<float>(Math::PI);
constexpr float HALF_PI = PI * 0.5f;

Node * vfx_host(Node * anchor)
{
  if (anchor == nullptr || !anchor->is_inside_tree())
    return nullptr;
  SceneTree * tree = anchor->get_tree();
  if (tree == nullptr)
    return nullptr;
  Node * current = tree->get_current_scene();
  return current != nullptr ? current : static_cast<Node *>(tree->get_root());
}

const char * texture_path_for(VfxHelper::SpriteKind kind)
{
  using S = VfxHelper::SpriteKind;
  switch (kind)
  {
    case S::SmokePuff:    return "res://vfx/textures/smoke_puff.png";
    case S::SmokeWisp:    return "res://vfx/textures/smoke_wisp.png";
    case S::SmokeRing:    return "res://vfx/textures/smoke_ring.png";
    case S::FlameWisp:    return "res://vfx/textures/flame_wisp.png";
    case S::FlameBurst:   return "res://vfx/textures/flame_burst.png";
    case S::SparkHit:     return "res://vfx/textures/spark_hit.png";
    case S::SparkBolt:    return "res://vfx/textures/spark_bolt.png";
    case S::FlareStar:    return "res://vfx/textures/flare_star.png";
    case S::SoftGlow:     return "res://vfx/textures/soft_glow.png";
    case S::TraceStreak:  return "res://vfx/textures/trace_streak.png";
    case S::RingSharp:    return "res://vfx/textures/ring_sharp.png";
    case S::RingGlow:     return "res://vfx/textures/ring_glow.png";
    case S::RingSoft:     return "res://vfx/textures/ring_soft.png";
    case S::TwirlVortex:  return "res://vfx/textures/twirl_vortex.png";
    case S::MagicSeal:    return "res://vfx/textures/magic_seal.png";
    case S::RitualRing:   return "res://vfx/textures/ritual_ring.png";
    case S::ScorchImpact: return "res://vfx/textures/scorch_impact.png";
    case S::SlashArc:     return "res://vfx/textures/slash_arc.png";
    case S::SlashWide:    return "res://vfx/textures/slash_wide.png";
    case S::ClawRake:     return "res://vfx/textures/claw_rake.png";
  }
  return "res://vfx/textures/soft_glow.png";
}

constexpr Designar::nat_t SPRITE_KIND_COUNT = 20;

Designar::FixedArray<Ref<Texture2D>> & sprite_cache()
{
  static Designar::FixedArray<Ref<Texture2D>> cache(SPRITE_KIND_COUNT);
  return cache;
}

Designar::HashMap<std::string, Ref<Texture2D>> & sprite_path_cache()
{
  static Designar::HashMap<std::string, Ref<Texture2D>> cache;
  return cache;
}

Ref<Texture2D> load_vfx_texture(VfxHelper::SpriteKind kind)
{
  // J-023: direct O(1) cache indexed by SpriteKind avoids repeated ResourceLoader lookups during combat.
  auto & cache = sprite_cache();
  const auto idx = static_cast<Designar::nat_t>(kind);
  if (idx < SPRITE_KIND_COUNT && cache[idx].is_valid())
    return cache[idx];

  const char * path = texture_path_for(kind);
  ResourceLoader * loader = ResourceLoader::get_singleton();
  if (loader == nullptr || !loader->exists(path))
    return Ref<Texture2D>();
  Ref<Texture2D> tex = loader->load(path);
  if (idx < SPRITE_KIND_COUNT && tex.is_valid())
    cache[idx] = tex;
  return tex;
}

Ref<Texture2D> load_vfx_texture(const char * path)
{
  auto & path_cache = sprite_path_cache();
  const std::string key(path);
  if (const Ref<Texture2D> * cached = path_cache.search(key))
    if (cached->is_valid())
      return *cached;

  ResourceLoader * loader = ResourceLoader::get_singleton();
  if (loader == nullptr || !loader->exists(path))
    return Ref<Texture2D>();
  Ref<Texture2D> tex = loader->load(path);
  if (tex.is_valid())
    path_cache.insert(key, tex);
  return tex;
}

Ref<StandardMaterial3D> make_vfx_material(
  const Ref<Texture2D> & tex,
  const Color & color,
  bool additive,
  BaseMaterial3D::BillboardMode billboard = BaseMaterial3D::BILLBOARD_DISABLED,
  bool vertex_color = false)
{
  Ref<StandardMaterial3D> mat;
  mat.instantiate();
  mat->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
  mat->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
  mat->set_depth_draw_mode(BaseMaterial3D::DEPTH_DRAW_DISABLED);
  mat->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
  if (additive)
    mat->set_blend_mode(BaseMaterial3D::BLEND_MODE_ADD);
  if (vertex_color)
    mat->set_flag(BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
  mat->set_albedo(color);
  if (tex.is_valid())
    mat->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, tex);
  if (billboard != BaseMaterial3D::BILLBOARD_DISABLED)
  {
    mat->set_billboard_mode(billboard);
    mat->set_flag(BaseMaterial3D::FLAG_BILLBOARD_KEEP_SCALE, true);
    if (billboard == BaseMaterial3D::BILLBOARD_PARTICLES)
    {
      mat->set_particles_anim_h_frames(1);
      mat->set_particles_anim_v_frames(1);
      mat->set_particles_anim_loop(false);
    }
  }
  return mat;
}

Ref<Curve> make_puff_scale_curve(float start_v, float peak_v, float end_v)
{
  Ref<Curve> curve;
  curve.instantiate();
  curve->add_point(Vector2(0.f, start_v));
  curve->add_point(Vector2(0.28f, peak_v));
  curve->add_point(Vector2(1.f, end_v));
  return curve;
}

MeshInstance3D * spawn_ground_quad(
  Node * host,
  const Vector3 & pos,
  const Ref<StandardMaterial3D> & mat,
  float y_offset = 0.06f)
{
  Ref<QuadMesh> quad;
  quad.instantiate();
  quad->set_size(Vector2(2.f, 2.f)); // Unit radius = 1.0 m so scale directly equals radius.
  quad->set_material(mat);

  MeshInstance3D * mesh = memnew(MeshInstance3D);
  mesh->set_mesh(quad);
  mesh->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  host->add_child(mesh);
  mesh->set_global_position(pos + Vector3(0.f, y_offset, 0.f));
  mesh->set_rotation(Vector3(-HALF_PI, UtilityFunctions::randf_range(0.f, PI * 2.f), 0.f));
  return mesh;
}
}

void VfxHelper::spawn_shockwave(
  Node * anchor,
  const Vector3 & world_pos,
  const Color & color,
  float start_radius,
  float end_radius,
  float duration)
{
  Node * host = vfx_host(anchor);
  if (host == nullptr)
    return;

  // 1. Crisp textured additive ring decal hugging the ground.
  const Ref<Texture2D> ring_tex = load_vfx_texture(SpriteKind::RingGlow);
  Ref<StandardMaterial3D> quad_mat = make_vfx_material(ring_tex, color, true);
  MeshInstance3D * decal = spawn_ground_quad(host, world_pos, quad_mat, 0.08f);
  decal->set_scale(Vector3(start_radius, start_radius, 1.f));

  Ref<Tween> qtween = decal->create_tween()->set_parallel(true);
  qtween->tween_property(decal, NodePath("scale"), Vector3(end_radius, end_radius, 1.f), duration)
    ->set_trans(Tween::TRANS_CUBIC)
    ->set_ease(Tween::EASE_OUT);
  qtween->tween_property(quad_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration)
    ->set_trans(Tween::TRANS_QUAD)
    ->set_ease(Tween::EASE_IN);
  qtween->chain()->tween_callback(Callable(decal, "queue_free"));

  // 2. Subtle 3D volumetric torus rim so the wave reads cleanly even from low camera angles.
  const Color rim_color = color.lerp(Color(1.f, 1.f, 1.f, color.a * 0.72f), 0.35f);
  Ref<StandardMaterial3D> rim_mat = make_vfx_material(Ref<Texture2D>(), rim_color, true);
  Ref<TorusMesh> torus;
  torus.instantiate();
  torus->set_inner_radius(0.84f);
  torus->set_outer_radius(1.0f);
  torus->set_rings(22);
  torus->set_ring_segments(6);
  torus->set_material(rim_mat);

  MeshInstance3D * ring = memnew(MeshInstance3D);
  ring->set_mesh(torus);
  ring->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  host->add_child(ring);
  ring->set_global_position(world_pos + Vector3(0.f, 0.14f, 0.f));
  ring->set_scale(Vector3(start_radius, 0.24f, start_radius));

  Ref<Tween> tween = ring->create_tween()->set_parallel(true);
  tween->tween_property(ring, NodePath("scale"), Vector3(end_radius * 0.96f, 0.05f, end_radius * 0.96f), duration)
    ->set_trans(Tween::TRANS_CUBIC)
    ->set_ease(Tween::EASE_OUT);
  tween->tween_property(rim_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration)
    ->set_trans(Tween::TRANS_QUAD)
    ->set_ease(Tween::EASE_IN);
  tween->chain()->tween_callback(Callable(ring, "queue_free"));
}

void VfxHelper::spawn_flash_light(
  Node * anchor,
  const Vector3 & world_pos,
  const Color & color,
  float energy,
  float range,
  float duration)
{
  Node * host = vfx_host(anchor);
  if (host == nullptr)
    return;

  OmniLight3D * light = memnew(OmniLight3D);
  light->set_color(color);
  light->set_param(Light3D::PARAM_ENERGY, energy);
  light->set_param(Light3D::PARAM_RANGE, range);
  light->set_param(Light3D::PARAM_SPECULAR, 0.18f);
  host->add_child(light);
  light->set_global_position(world_pos);

  Ref<Tween> tween = light->create_tween();
  tween->tween_property(light, NodePath("light_energy"), 0.f, duration)
    ->set_trans(Tween::TRANS_EXPO)
    ->set_ease(Tween::EASE_OUT);
  tween->tween_callback(Callable(light, "queue_free"));
}

void VfxHelper::spawn_burst(
  Node * anchor,
  const Vector3 & world_pos,
  const Color & start_color,
  const Color & end_color,
  int amount,
  float speed,
  float size,
  float lifetime,
  float gravity,
  bool rising)
{
  // Upgraded: use soft glowing/wispy CC0 sprites instead of harsh floating cubes.
  const SpriteKind kind = rising ? SpriteKind::SmokeWisp : SpriteKind::SparkHit;
  const float sprite_size = CLAMP(size * (rising ? 4.4f : 3.2f), 0.18f, 0.85f);
  spawn_sprite_burst(
    anchor,
    world_pos,
    kind,
    start_color,
    end_color,
    amount,
    speed,
    sprite_size,
    lifetime,
    gravity,
    true,
    rising,
    0.85f);
}

void VfxHelper::spawn_sprite_burst(
  Node * anchor,
  const Vector3 & world_pos,
  SpriteKind kind,
  const Color & start_color,
  const Color & end_color,
  int amount,
  float speed,
  float sprite_size,
  float lifetime,
  float gravity,
  bool additive,
  bool ring_emit,
  float ring_radius)
{
  Node * host = vfx_host(anchor);
  if (host == nullptr)
    return;

  const Ref<Texture2D> tex = load_vfx_texture(kind);
  Ref<StandardMaterial3D> mat = make_vfx_material(
    tex,
    Color(1.f, 1.f, 1.f, 1.f),
    additive,
    BaseMaterial3D::BILLBOARD_PARTICLES,
    true);

  Ref<QuadMesh> mesh;
  mesh.instantiate();
  mesh->set_size(Vector2(sprite_size, sprite_size));
  mesh->set_material(mat);

  Ref<Gradient> ramp;
  ramp.instantiate();
  PackedFloat32Array offsets;
  offsets.push_back(0.f);
  offsets.push_back(0.28f);
  offsets.push_back(1.f);
  ramp->set_offsets(offsets);
  PackedColorArray colors;
  colors.push_back(start_color);
  colors.push_back(start_color.lerp(end_color, 0.35f));
  colors.push_back(end_color);
  ramp->set_colors(colors);

  CPUParticles3D * particles = memnew(CPUParticles3D);
  particles->set_mesh(mesh);
  particles->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  particles->set_amount(amount);
  particles->set_lifetime(lifetime);
  particles->set_one_shot(true);
  particles->set_explosiveness_ratio(0.9f);
  particles->set_use_local_coordinates(false);
  particles->set_color_ramp(ramp);
  particles->set_param_curve(CPUParticles3D::PARAM_SCALE, make_puff_scale_curve(0.45f, 1.25f, 0.25f));
  particles->set_gravity(Vector3(0.f, gravity, 0.f));
  particles->set_direction(ring_emit ? Vector3(0.f, 1.f, 0.f) : Vector3(0.f, 0.55f, 0.f));
  particles->set_spread(ring_emit ? 42.f : 135.f);
  particles->set_param_min(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, speed * 0.4f);
  particles->set_param_max(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, speed);
  particles->set_param_min(CPUParticles3D::PARAM_SCALE, 0.72f);
  particles->set_param_max(CPUParticles3D::PARAM_SCALE, 1.42f);
  particles->set_param_min(CPUParticles3D::PARAM_ANGLE, 0.f);
  particles->set_param_max(CPUParticles3D::PARAM_ANGLE, 360.f);
  particles->set_param_min(CPUParticles3D::PARAM_ANGULAR_VELOCITY, -95.f);
  particles->set_param_max(CPUParticles3D::PARAM_ANGULAR_VELOCITY, 95.f);
  particles->set_param_min(CPUParticles3D::PARAM_DAMPING, 1.4f);
  particles->set_param_max(CPUParticles3D::PARAM_DAMPING, 2.8f);

  if (ring_emit)
  {
    particles->set_emission_shape(CPUParticles3D::EMISSION_SHAPE_RING);
    particles->set_emission_ring_axis(Vector3(0.f, 1.f, 0.f));
    particles->set_emission_ring_radius(ring_radius);
    particles->set_emission_ring_inner_radius(ring_radius * 0.2f);
    particles->set_emission_ring_height(0.25f);
  }

  host->add_child(particles);
  particles->set_global_position(world_pos);
  particles->set_emitting(true);

  Ref<SceneTreeTimer> timer = host->get_tree()->create_timer(lifetime + 0.35);
  timer->connect("timeout", Callable(particles, "queue_free"));
}

void VfxHelper::spawn_slash_arc(
  Node * anchor,
  const Vector3 & world_pos,
  float yaw,
  float tilt_roll,
  float radius,
  const Color & color,
  SlashStyle style,
  float duration,
  bool flip_direction)
{
  Node * host = vfx_host(anchor);
  if (host == nullptr)
    return;

  Node3D * root = memnew(Node3D);
  host->add_child(root);
  root->set_global_position(world_pos);
  root->set_basis(Basis(Vector3(0.f, 1.f, 0.f), yaw) * Basis(Vector3(0.f, 0.f, 1.f), tilt_roll));

  const float sign = flip_direction ? -1.f : 1.f;

  if (style == SlashStyle::ClawRake)
  {
    // Triple razor claw rake (two layered additive planes: colored aura + white-hot core).
    const Ref<Texture2D> claw_tex = load_vfx_texture(SpriteKind::ClawRake);
    Ref<StandardMaterial3D> outer_mat = make_vfx_material(claw_tex, color, true);
    Ref<StandardMaterial3D> core_mat = make_vfx_material(claw_tex, color.lerp(Color(1.f, 1.f, 1.f, color.a), 0.65f), true);

    Ref<QuadMesh> q_outer;
    q_outer.instantiate();
    q_outer->set_size(Vector2(radius * 2.1f, radius * 2.1f));
    q_outer->set_material(outer_mat);

    Ref<QuadMesh> q_core;
    q_core.instantiate();
    q_core->set_size(Vector2(radius * 1.85f, radius * 1.85f));
    q_core->set_material(core_mat);

    MeshInstance3D * m_outer = memnew(MeshInstance3D);
    m_outer->set_mesh(q_outer);
    m_outer->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
    m_outer->set_rotation(Vector3(-HALF_PI * 0.45f, 0.f, flip_direction ? PI * 0.5f : 0.f));
    m_outer->set_position(Vector3(0.f, 0.f, radius * 0.55f));
    root->add_child(m_outer);

    MeshInstance3D * m_core = memnew(MeshInstance3D);
    m_core->set_mesh(q_core);
    m_core->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
    m_core->set_rotation(m_outer->get_rotation());
    m_core->set_position(m_outer->get_position() + Vector3(0.f, 0.03f, 0.04f));
    root->add_child(m_core);

    root->set_scale(Vector3(0.55f, 0.55f, 0.55f));
    Ref<Tween> tw = root->create_tween()->set_parallel(true);
    tw->tween_property(root, NodePath("scale"), Vector3(1.22f, 1.22f, 1.22f), duration)
      ->set_trans(Tween::TRANS_EXPO)
      ->set_ease(Tween::EASE_OUT);
    tw->tween_property(m_outer, NodePath("position:z"), radius * 0.95f, duration)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_OUT);
    tw->tween_property(m_core, NodePath("position:z"), radius * 0.98f, duration)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_OUT);
    tw->tween_property(outer_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 0.72f)
      ->set_delay(duration * 0.28f)
      ->set_trans(Tween::TRANS_QUAD)
      ->set_ease(Tween::EASE_IN);
    tw->tween_property(core_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 0.55f)
      ->set_delay(duration * 0.18f)
      ->set_trans(Tween::TRANS_QUAD)
      ->set_ease(Tween::EASE_IN);
    tw->chain()->tween_callback(Callable(root, "queue_free"));
    return;
  }

  if (style == SlashStyle::LungePierce)
  {
    // Crossed 3D thrust wave using Cethiel's 6-frame pierce_strip flipbook so it reads from all angles.
    const Ref<Texture2D> strip_tex = load_vfx_texture("res://vfx/textures/pierce_strip.png");
    Ref<StandardMaterial3D> mat = make_vfx_material(strip_tex, color, true);
    mat->set_uv1_scale(Vector3(1.f / 6.f, 1.f, 1.f));
    mat->set_uv1_offset(Vector3(0.f, 0.f, 0.f));

    Ref<QuadMesh> quad;
    quad.instantiate();
    quad->set_size(Vector2(radius * 2.3f, radius * 1.4f));
    quad->set_material(mat);

    for (int plane = 0; plane < 2; ++plane)
    {
      MeshInstance3D * m = memnew(MeshInstance3D);
      m->set_mesh(quad);
      m->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
      m->set_position(Vector3(0.f, 0.f, radius * 0.85f));
      m->set_rotation(plane == 0 ? Vector3(-HALF_PI, -HALF_PI, 0.f) : Vector3(0.f, -HALF_PI, 0.f));
      root->add_child(m);
    }

    root->set_scale(Vector3(0.75f, 0.75f, 0.75f));
    Ref<Tween> tw = root->create_tween()->set_parallel(true);
    tw->tween_property(root, NodePath("scale"), Vector3(1.25f, 1.25f, 1.38f), duration)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_OUT);
    const float frame_dt = duration / 6.f;
    for (int f = 1; f < 6; ++f)
      tw->tween_property(mat.ptr(), NodePath("uv1_offset:x"), static_cast<float>(f) / 6.f, 0.0)->set_delay(frame_dt * f);
    tw->tween_property(mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 0.4f)
      ->set_delay(duration * 0.6f);
    tw->chain()->tween_callback(Callable(root, "queue_free"));
    return;
  }

  // Sweeping blade / heavy blade / sack sweep:
  // Layer 1: 6-frame animated Cethiel slash flipbook in the swing plane.
  const Ref<Texture2D> strip_tex = load_vfx_texture("res://vfx/textures/slash_strip.png");
  Ref<StandardMaterial3D> strip_mat = make_vfx_material(strip_tex, color, true);
  strip_mat->set_uv1_scale(Vector3(1.f / 6.f, 1.f, 1.f));
  strip_mat->set_uv1_offset(Vector3(0.f, 0.f, 0.f));

  const float size_mult = style == SlashStyle::HeavyBlade ? 2.65f
                        : style == SlashStyle::SackSweep  ? 2.85f
                                                          : 2.25f;

  Ref<QuadMesh> strip_quad;
  strip_quad.instantiate();
  strip_quad->set_size(Vector2(radius * size_mult, radius * size_mult));
  strip_quad->set_material(strip_mat);

  MeshInstance3D * strip_mesh = memnew(MeshInstance3D);
  strip_mesh->set_mesh(strip_quad);
  strip_mesh->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  strip_mesh->set_rotation(Vector3(-HALF_PI, flip_direction ? PI : 0.f, 0.f));
  strip_mesh->set_scale(Vector3(sign, 1.f, 1.f));
  strip_mesh->set_position(Vector3(0.f, 0.f, radius * 0.25f));
  root->add_child(strip_mesh);

  // Layer 2: Crisp spinning white-hot crescent core (Kenney slash_arc / slash_wide).
  const SpriteKind core_kind = (style == SlashStyle::Blade) ? SpriteKind::SlashArc : SpriteKind::SlashWide;
  const Ref<Texture2D> core_tex = load_vfx_texture(core_kind);
  const Color core_color = color.lerp(Color(1.f, 1.f, 1.f, color.a), 0.58f);
  Ref<StandardMaterial3D> core_mat = make_vfx_material(core_tex, core_color, true);

  Ref<QuadMesh> core_quad;
  core_quad.instantiate();
  core_quad->set_size(Vector2(radius * (size_mult * 0.92f), radius * (size_mult * 0.92f)));
  core_quad->set_material(core_mat);

  MeshInstance3D * core_mesh = memnew(MeshInstance3D);
  core_mesh->set_mesh(core_quad);
  core_mesh->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  core_mesh->set_rotation(Vector3(-HALF_PI, -0.75f * sign, 0.f));
  core_mesh->set_position(Vector3(0.f, 0.03f, radius * 0.18f));
  root->add_child(core_mesh);

  root->set_scale(Vector3(0.76f, 0.76f, 0.76f));
  Ref<Tween> tw = root->create_tween()->set_parallel(true);
  tw->tween_property(root, NodePath("scale"), Vector3(1.18f, 1.18f, 1.18f), duration)
    ->set_trans(Tween::TRANS_CUBIC)
    ->set_ease(Tween::EASE_OUT);

  // Step through all 6 flipbook frames crisply without UV smearing.
  const float frame_dt = duration / 6.f;
  for (int f = 1; f < 6; ++f)
    tw->tween_property(strip_mat.ptr(), NodePath("uv1_offset:x"), static_cast<float>(f) / 6.f, 0.0)->set_delay(frame_dt * f);

  tw->tween_property(core_mesh, NodePath("rotation:y"), 0.85f * sign, duration)
    ->set_trans(Tween::TRANS_CUBIC)
    ->set_ease(Tween::EASE_OUT);
  tw->tween_property(strip_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 0.42f)
    ->set_delay(duration * 0.58f);
  tw->tween_property(core_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 0.55f)
    ->set_delay(duration * 0.35f);
  tw->chain()->tween_callback(Callable(root, "queue_free"));
}

void VfxHelper::spawn_spectral_pillar(
  Node * anchor,
  const Vector3 & world_pos,
  const Color & core_color,
  const Color & outer_color,
  float radius,
  float height,
  float duration,
  bool fiery)
{
  Node * host = vfx_host(anchor);
  if (host == nullptr)
    return;

  Node3D * root = memnew(Node3D);
  host->add_child(root);
  root->set_global_position(world_pos);

  // 1. Outer swirling open-ended energy cylinder (twirl_vortex scrolling up & spinning).
  const Ref<Texture2D> vortex_tex = load_vfx_texture(SpriteKind::TwirlVortex);
  Ref<StandardMaterial3D> outer_mat = make_vfx_material(vortex_tex, outer_color, true);
  outer_mat->set_uv1_scale(Vector3(2.f, 1.4f, 1.f));

  Ref<CylinderMesh> outer_cyl;
  outer_cyl.instantiate();
  outer_cyl->set_cap_top(false);
  outer_cyl->set_cap_bottom(false);
  outer_cyl->set_bottom_radius(radius * 0.92f);
  outer_cyl->set_top_radius(radius * 1.35f);
  outer_cyl->set_height(height);
  outer_cyl->set_radial_segments(18);
  outer_cyl->set_rings(1);
  outer_cyl->set_material(outer_mat);

  MeshInstance3D * outer_mesh = memnew(MeshInstance3D);
  outer_mesh->set_mesh(outer_cyl);
  outer_mesh->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  outer_mesh->set_position(Vector3(0.f, height * 0.5f, 0.f));
  outer_mesh->set_scale(Vector3(0.45f, 0.15f, 0.45f));
  root->add_child(outer_mesh);

  // 2. Bright counter-rotating inner beam core.
  const Ref<Texture2D> core_tex = load_vfx_texture(fiery ? SpriteKind::FlameWisp : SpriteKind::TraceStreak);
  Ref<StandardMaterial3D> core_mat = make_vfx_material(core_tex, core_color, true);
  core_mat->set_uv1_scale(Vector3(3.f, 1.f, 1.f));

  Ref<CylinderMesh> inner_cyl;
  inner_cyl.instantiate();
  inner_cyl->set_cap_top(false);
  inner_cyl->set_cap_bottom(false);
  inner_cyl->set_bottom_radius(radius * 0.52f);
  inner_cyl->set_top_radius(radius * 0.72f);
  inner_cyl->set_height(height * 1.08f);
  inner_cyl->set_radial_segments(14);
  inner_cyl->set_rings(1);
  inner_cyl->set_material(core_mat);

  MeshInstance3D * inner_mesh = memnew(MeshInstance3D);
  inner_mesh->set_mesh(inner_cyl);
  inner_mesh->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  inner_mesh->set_position(Vector3(0.f, height * 0.54f, 0.f));
  inner_mesh->set_scale(Vector3(0.35f, 0.1f, 0.35f));
  root->add_child(inner_mesh);

  // 3. Rotating ritual ground seal anchored at the base of the pillar.
  const Ref<Texture2D> seal_tex = load_vfx_texture(fiery ? SpriteKind::MagicSeal : SpriteKind::RitualRing);
  Ref<StandardMaterial3D> seal_mat = make_vfx_material(seal_tex, core_color, true);
  Ref<QuadMesh> seal_quad;
  seal_quad.instantiate();
  seal_quad->set_size(Vector2(radius * 3.4f, radius * 3.4f));
  seal_quad->set_material(seal_mat);

  MeshInstance3D * seal_mesh = memnew(MeshInstance3D);
  seal_mesh->set_mesh(seal_quad);
  seal_mesh->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  seal_mesh->set_position(Vector3(0.f, 0.07f, 0.f));
  seal_mesh->set_rotation(Vector3(-HALF_PI, 0.f, 0.f));
  seal_mesh->set_scale(Vector3(0.35f, 0.35f, 1.f));
  root->add_child(seal_mesh);

  // Animate fast eruption, swirling spin, vertical UV rise, and clean dissolve.
  Ref<Tween> tw = root->create_tween()->set_parallel(true);
  tw->tween_property(outer_mesh, NodePath("scale"), Vector3(1.18f, 1.0f, 1.18f), duration * 0.24f)
    ->set_trans(Tween::TRANS_EXPO)
    ->set_ease(Tween::EASE_OUT);
  tw->tween_property(inner_mesh, NodePath("scale"), Vector3(1.0f, 1.0f, 1.0f), duration * 0.2f)
    ->set_trans(Tween::TRANS_EXPO)
    ->set_ease(Tween::EASE_OUT);
  tw->tween_property(seal_mesh, NodePath("scale"), Vector3(1.22f, 1.22f, 1.f), duration * 0.32f)
    ->set_trans(Tween::TRANS_BACK)
    ->set_ease(Tween::EASE_OUT);

  tw->tween_property(outer_mesh, NodePath("rotation:y"), PI * 2.2f, duration);
  tw->tween_property(inner_mesh, NodePath("rotation:y"), -PI * 2.8f, duration);
  tw->tween_property(seal_mesh, NodePath("rotation:y"), PI * 1.1f, duration);
  tw->tween_property(outer_mat.ptr(), NodePath("uv1_offset:y"), -1.4f, duration);
  tw->tween_property(core_mat.ptr(), NodePath("uv1_offset:y"), -1.8f, duration);

  tw->tween_property(outer_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 0.52f)
    ->set_delay(duration * 0.48f)
    ->set_trans(Tween::TRANS_QUAD)
    ->set_ease(Tween::EASE_IN);
  tw->tween_property(core_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 0.45f)
    ->set_delay(duration * 0.42f)
    ->set_trans(Tween::TRANS_QUAD)
    ->set_ease(Tween::EASE_IN);
  tw->tween_property(seal_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 0.45f)
    ->set_delay(duration * 0.55f)
    ->set_trans(Tween::TRANS_QUAD)
    ->set_ease(Tween::EASE_IN);
  tw->chain()->tween_callback(Callable(root, "queue_free"));

  // 4. Rising spectral wisps or flames + dynamic pillar illumination.
  spawn_sprite_burst(
    anchor,
    world_pos + Vector3(0.f, 0.35f, 0.f),
    fiery ? SpriteKind::FlameWisp : SpriteKind::SmokeWisp,
    core_color,
    Color(outer_color.r * 0.4f, outer_color.g * 0.4f, outer_color.b * 0.4f, 0.f),
    28,
    5.8f,
    0.72f,
    duration * 0.92f,
    2.4f,
    true,
    true,
    radius * 0.85f);

  spawn_flash_light(anchor, world_pos + Vector3(0.f, height * 0.32f, 0.f), core_color, 4.6f, 14.f, duration * 0.72f);
}

void VfxHelper::spawn_sonic_rings(
  Node * anchor,
  const Vector3 & world_pos,
  const Color & color,
  float max_radius,
  int ring_count,
  float duration)
{
  Node * host = vfx_host(anchor);
  if (host == nullptr)
    return;

  const Ref<Texture2D> glow_tex = load_vfx_texture(SpriteKind::RingGlow);
  const Ref<Texture2D> sharp_tex = load_vfx_texture(SpriteKind::RingSharp);
  const int count = CLAMP(ring_count, 1, 5);

  for (int i = 0; i < count; ++i)
  {
    const float delay = i * 0.085f;
    const float ring_dur = duration * (0.85f + 0.12f * i);
    const float y_off = 0.25f + i * 0.55f;
    const Color c = i == 0 ? color.lerp(Color(1.f, 1.f, 1.f, color.a), 0.38f) : color;
    Ref<StandardMaterial3D> mat = make_vfx_material((i % 2 == 0) ? glow_tex : sharp_tex, c, true);

    MeshInstance3D * ring = spawn_ground_quad(host, world_pos, mat, y_off);
    ring->set_scale(Vector3(0.45f, 0.45f, 1.f));
    if (delay > 0.f)
      mat->set_albedo(Color(c.r, c.g, c.b, 0.f));

    Ref<Tween> tw = ring->create_tween()->set_parallel(true);
    if (delay > 0.f)
      tw->tween_property(mat.ptr(), NodePath("albedo_color:a"), c.a, 0.04f)->set_delay(delay);
    tw->tween_property(ring, NodePath("scale"), Vector3(max_radius * (0.88f + 0.14f * i), max_radius * (0.88f + 0.14f * i), 1.f), ring_dur)
      ->set_delay(delay)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_OUT);
    tw->tween_property(ring, NodePath("position:y"), world_pos.y + y_off + 0.55f, ring_dur)
      ->set_delay(delay)
      ->set_trans(Tween::TRANS_SINE)
      ->set_ease(Tween::EASE_OUT);
    tw->tween_property(mat.ptr(), NodePath("albedo_color:a"), 0.f, ring_dur * 0.65f)
      ->set_delay(delay + ring_dur * 0.35f)
      ->set_trans(Tween::TRANS_QUAD)
      ->set_ease(Tween::EASE_IN);
    tw->chain()->tween_callback(Callable(ring, "queue_free"));
  }

  // Central billboarded sonic flash pulse at chest/head height so it punches straight toward the camera.
  Ref<StandardMaterial3D> pulse_mat = make_vfx_material(glow_tex, color, true, BaseMaterial3D::BILLBOARD_ENABLED);
  Ref<QuadMesh> pquad;
  pquad.instantiate();
  pquad->set_size(Vector2(1.4f, 1.4f));
  pquad->set_material(pulse_mat);
  MeshInstance3D * pulse = memnew(MeshInstance3D);
  pulse->set_mesh(pquad);
  pulse->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  host->add_child(pulse);
  pulse->set_global_position(world_pos + Vector3(0.f, 1.85f, 0.f));
  pulse->set_scale(Vector3(0.4f, 0.4f, 0.4f));

  Ref<Tween> ptw = pulse->create_tween()->set_parallel(true);
  ptw->tween_property(pulse, NodePath("scale"), Vector3(max_radius * 0.62f, max_radius * 0.62f, max_radius * 0.62f), duration * 0.72f)
    ->set_trans(Tween::TRANS_EXPO)
    ->set_ease(Tween::EASE_OUT);
  ptw->tween_property(pulse_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 0.68f)
    ->set_trans(Tween::TRANS_QUAD)
    ->set_ease(Tween::EASE_IN);
  ptw->chain()->tween_callback(Callable(pulse, "queue_free"));

  // Outward cold howling wind streaks.
  spawn_sprite_burst(
    anchor,
    world_pos + Vector3(0.f, 1.5f, 0.f),
    SpriteKind::TraceStreak,
    color,
    Color(color.r * 0.3f, color.g * 0.3f, color.b * 0.4f, 0.f),
    24,
    9.2f,
    0.58f,
    0.45f,
    0.f,
    true,
    true,
    1.0f);
}

void VfxHelper::spawn_ground_slam(
  Node * anchor,
  const Vector3 & world_pos,
  const Color & accent_color,
  const Color & dust_color,
  float radius,
  float duration)
{
  Node * host = vfx_host(anchor);
  if (host == nullptr)
    return;

  // 1. Lingering ground scorch/shatter burst decal.
  const Ref<Texture2D> scorch_tex = load_vfx_texture(SpriteKind::ScorchImpact);
  Ref<StandardMaterial3D> scorch_mat = make_vfx_material(scorch_tex, accent_color, true);
  MeshInstance3D * scorch = spawn_ground_quad(host, world_pos, scorch_mat, 0.05f);
  scorch->set_scale(Vector3(radius * 0.35f, radius * 0.35f, 1.f));

  Ref<Tween> stw = scorch->create_tween()->set_parallel(true);
  stw->tween_property(scorch, NodePath("scale"), Vector3(radius * 0.88f, radius * 0.88f, 1.f), duration * 0.32f)
    ->set_trans(Tween::TRANS_EXPO)
    ->set_ease(Tween::EASE_OUT);
  stw->tween_property(scorch_mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 1.45f)
    ->set_delay(duration * 0.35f)
    ->set_trans(Tween::TRANS_SINE)
    ->set_ease(Tween::EASE_IN);
  stw->chain()->tween_callback(Callable(scorch, "queue_free"));

  // 2. Primary + secondary shockwaves.
  spawn_shockwave(anchor, world_pos, accent_color, 0.45f, radius, duration);
  spawn_shockwave(anchor, world_pos, accent_color.lerp(Color(1.f, 1.f, 1.f, accent_color.a * 0.65f), 0.3f), 0.25f, radius * 0.68f, duration * 0.68f);

  // 3. Billowing stylized dust/smoke cloud ring (alpha-blended so it reads with grounded weight).
  spawn_sprite_burst(
    anchor,
    world_pos + Vector3(0.f, 0.18f, 0.f),
    SpriteKind::SmokePuff,
    dust_color,
    Color(dust_color.r * 0.55f, dust_color.g * 0.55f, dust_color.b * 0.55f, 0.f),
    26,
    4.6f,
    0.85f,
    0.85f,
    -1.4f,
    false,
    true,
    radius * 0.48f);

  // 4. Flying hot impact sparks + flash light.
  spawn_sprite_burst(
    anchor,
    world_pos + Vector3(0.f, 0.25f, 0.f),
    SpriteKind::SparkHit,
    accent_color,
    Color(accent_color.r * 0.35f, accent_color.g * 0.35f, accent_color.b * 0.35f, 0.f),
    20,
    7.2f,
    0.34f,
    0.48f,
    -9.5f,
    true,
    true,
    radius * 0.32f);

  spawn_flash_light(anchor, world_pos + Vector3(0.f, 0.7f, 0.f), accent_color, 3.4f, radius * 2.2f, 0.28f);
}

void VfxHelper::spawn_hit_impact(
  Node * anchor,
  const Vector3 & world_pos,
  const Vector3 & normal_dir,
  const Color & color,
  float scale,
  bool fiery)
{
  Node * host = vfx_host(anchor);
  if (host == nullptr)
    return;

  // 1. Crisp blazing billboard star flare at the exact point of contact.
  const Ref<Texture2D> star_tex = load_vfx_texture(SpriteKind::FlareStar);
  const Color core_col = color.lerp(Color(1.f, 1.f, 1.f, 1.f), 0.55f);
  Ref<StandardMaterial3D> star_mat = make_vfx_material(star_tex, core_col, true, BaseMaterial3D::BILLBOARD_ENABLED);

  Ref<QuadMesh> squad;
  squad.instantiate();
  squad->set_size(Vector2(0.85f * scale, 0.85f * scale));
  squad->set_material(star_mat);

  MeshInstance3D * star = memnew(MeshInstance3D);
  star->set_mesh(squad);
  star->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  host->add_child(star);
  star->set_global_position(world_pos);
  star->set_scale(Vector3(0.35f, 0.35f, 0.35f));

  Ref<Tween> tw = star->create_tween()->set_parallel(true);
  tw->tween_property(star, NodePath("scale"), Vector3(1.38f, 1.38f, 1.38f), 0.16f)
    ->set_trans(Tween::TRANS_EXPO)
    ->set_ease(Tween::EASE_OUT);
  tw->tween_property(star_mat.ptr(), NodePath("albedo_color:a"), 0.f, 0.19f)
    ->set_trans(Tween::TRANS_QUAD)
    ->set_ease(Tween::EASE_IN);
  tw->chain()->tween_callback(Callable(star, "queue_free"));

  // 2. Directional impact sparks / elemental flame burst.
  const SpriteKind spark_kind = fiery ? SpriteKind::FlameBurst : SpriteKind::SparkHit;
  const Ref<Texture2D> spark_tex = load_vfx_texture(spark_kind);
  Ref<StandardMaterial3D> smat = make_vfx_material(
    spark_tex,
    Color(1.f, 1.f, 1.f, 1.f),
    true,
    BaseMaterial3D::BILLBOARD_PARTICLES,
    true);

  Ref<QuadMesh> pquad;
  pquad.instantiate();
  pquad->set_size(Vector2(0.32f * scale, 0.32f * scale));
  pquad->set_material(smat);

  Ref<Gradient> ramp;
  ramp.instantiate();
  PackedColorArray cols;
  cols.push_back(core_col);
  cols.push_back(Color(color.r * 0.5f, color.g * 0.45f, color.b * 0.45f, 0.f));
  ramp->set_colors(cols);

  Vector3 dir = normal_dir.length_squared() > 0.01f ? normal_dir.normalized() : Vector3(0.f, 0.6f, 0.f);
  dir = (dir + Vector3(0.f, 0.35f, 0.f)).normalized();

  CPUParticles3D * p = memnew(CPUParticles3D);
  p->set_mesh(pquad);
  p->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  p->set_amount(fiery ? 16 : 12);
  p->set_lifetime(0.34);
  p->set_one_shot(true);
  p->set_explosiveness_ratio(0.95f);
  p->set_use_local_coordinates(false);
  p->set_color_ramp(ramp);
  p->set_param_curve(CPUParticles3D::PARAM_SCALE, make_puff_scale_curve(0.9f, 1.15f, 0.15f));
  p->set_direction(dir);
  p->set_spread(52.f);
  p->set_gravity(Vector3(0.f, fiery ? 1.5f : -9.5f, 0.f));
  p->set_param_min(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, 2.8f * scale);
  p->set_param_max(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, 6.8f * scale);
  p->set_param_min(CPUParticles3D::PARAM_ANGLE, 0.f);
  p->set_param_max(CPUParticles3D::PARAM_ANGLE, 360.f);
  p->set_param_min(CPUParticles3D::PARAM_DAMPING, 2.2f);
  p->set_param_max(CPUParticles3D::PARAM_DAMPING, 4.0f);
  host->add_child(p);
  p->set_global_position(world_pos);
  p->set_emitting(true);

  Ref<SceneTreeTimer> timer = host->get_tree()->create_timer(0.6);
  timer->connect("timeout", Callable(p, "queue_free"));
}

void VfxHelper::spawn_ground_telegraph(
  Node * anchor,
  const Vector3 & world_pos,
  const Color & color,
  float radius,
  float duration)
{
  Node * host = vfx_host(anchor);
  if (host == nullptr)
    return;

  const Ref<Texture2D> seal_tex = load_vfx_texture(SpriteKind::RitualRing);
  Ref<StandardMaterial3D> mat = make_vfx_material(seal_tex, Color(color.r, color.g, color.b, 0.f), true);
  MeshInstance3D * ring = spawn_ground_quad(host, world_pos, mat, 0.06f);
  ring->set_scale(Vector3(radius * 0.45f, radius * 0.45f, 1.f));

  Ref<Tween> tw = ring->create_tween()->set_parallel(true);
  tw->tween_property(ring, NodePath("scale"), Vector3(radius, radius, 1.f), duration * 0.72f)
    ->set_trans(Tween::TRANS_CUBIC)
    ->set_ease(Tween::EASE_OUT);
  tw->tween_property(ring, NodePath("rotation:y"), ring->get_rotation().y + PI * 0.85f, duration);
  tw->tween_property(mat.ptr(), NodePath("albedo_color:a"), color.a, duration * 0.35f)
    ->set_trans(Tween::TRANS_SINE)
    ->set_ease(Tween::EASE_OUT);
  tw->tween_property(mat.ptr(), NodePath("albedo_color:a"), 0.f, duration * 0.32f)
    ->set_delay(duration * 0.68f)
    ->set_trans(Tween::TRANS_QUAD)
    ->set_ease(Tween::EASE_IN);
  tw->chain()->tween_callback(Callable(ring, "queue_free"));
}

CPUParticles3D * VfxHelper::create_sprite_particles(
  SpriteKind kind,
  const Color & start_color,
  const Color & end_color,
  int amount,
  float sprite_size,
  float lifetime,
  float speed,
  float gravity,
  bool additive,
  float ring_radius)
{
  const Ref<Texture2D> tex = load_vfx_texture(kind);
  Ref<StandardMaterial3D> mat = make_vfx_material(
    tex,
    Color(1.f, 1.f, 1.f, 1.f),
    additive,
    BaseMaterial3D::BILLBOARD_PARTICLES,
    true);

  Ref<QuadMesh> mesh;
  mesh.instantiate();
  mesh->set_size(Vector2(sprite_size, sprite_size));
  mesh->set_material(mat);

  Ref<Gradient> ramp;
  ramp.instantiate();
  PackedFloat32Array offsets;
  offsets.push_back(0.f);
  offsets.push_back(0.25f);
  offsets.push_back(1.f);
  ramp->set_offsets(offsets);
  PackedColorArray cols;
  cols.push_back(Color(start_color.r, start_color.g, start_color.b, 0.f));
  cols.push_back(start_color);
  cols.push_back(end_color);
  ramp->set_colors(cols);

  CPUParticles3D * particles = memnew(CPUParticles3D);
  particles->set_mesh(mesh);
  particles->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
  particles->set_amount(amount);
  particles->set_lifetime(lifetime);
  particles->set_use_local_coordinates(false);
  particles->set_color_ramp(ramp);
  particles->set_param_curve(CPUParticles3D::PARAM_SCALE, make_puff_scale_curve(0.55f, 1.15f, 0.35f));
  particles->set_direction(Vector3(0.f, 1.f, 0.f));
  particles->set_spread(36.f);
  particles->set_gravity(Vector3(0.f, gravity, 0.f));
  particles->set_param_min(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, speed * 0.45f);
  particles->set_param_max(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, speed);
  particles->set_param_min(CPUParticles3D::PARAM_SCALE, 0.72f);
  particles->set_param_max(CPUParticles3D::PARAM_SCALE, 1.38f);
  particles->set_param_min(CPUParticles3D::PARAM_ANGLE, 0.f);
  particles->set_param_max(CPUParticles3D::PARAM_ANGLE, 360.f);
  particles->set_param_min(CPUParticles3D::PARAM_ANGULAR_VELOCITY, -55.f);
  particles->set_param_max(CPUParticles3D::PARAM_ANGULAR_VELOCITY, 55.f);

  if (ring_radius > 0.01f)
  {
    particles->set_emission_shape(CPUParticles3D::EMISSION_SHAPE_RING);
    particles->set_emission_ring_axis(Vector3(0.f, 1.f, 0.f));
    particles->set_emission_ring_radius(ring_radius);
    particles->set_emission_ring_inner_radius(ring_radius * 0.25f);
    particles->set_emission_ring_height(0.8f);
  }
  return particles;
}

void VfxHelper::spawn_boss_dust_dissolve(
  Node * anchor,
  Node3D * model,
  const Color & dust_color,
  const Color & glow_color,
  float rise_height,
  float body_radius,
  float body_height,
  float delay,
  float duration)
{
  Node * host = vfx_host(anchor);
  if (host == nullptr || model == nullptr)
    return;

  const Vector3 base_pos = model->get_global_position();

  // 1. Duplicate every surface material on the boss model so we can fade & glow safely without
  // mutating shared .glb resources, then lift the body into the air as it dissipates.
  Designar::DynArray<Ref<StandardMaterial3D>> mats;
  Designar::DynArray<MeshInstance3D *> mesh_nodes;
  const TypedArray<Node> found_meshes = model->find_children("*", "MeshInstance3D", true, false);
  for (int i = 0; i < found_meshes.size(); ++i)
  {
    MeshInstance3D * mi = Object::cast_to<MeshInstance3D>(found_meshes[i]);
    if (mi == nullptr || !mi->get_mesh().is_valid())
      continue;
    mesh_nodes.append(mi);
    const int surf_count = mi->get_mesh()->get_surface_count();
    for (int s = 0; s < surf_count; ++s)
    {
      Ref<StandardMaterial3D> src = mi->get_active_material(s);
      if (!src.is_valid())
        continue;
      Ref<StandardMaterial3D> dup = src->duplicate();
      dup->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
      dup->set_cull_mode(BaseMaterial3D::CULL_BACK);
      dup->set_feature(BaseMaterial3D::FEATURE_EMISSION, true);
      mi->set_surface_override_material(s, dup);
      mats.append(dup);
    }
  }

  const Vector3 base_scale = model->get_scale();
  Ref<Tween> mtw = model->create_tween()->set_parallel(true);
  mtw->tween_property(model, NodePath("position:y"), model->get_position().y + rise_height, duration)
    ->set_delay(delay)
    ->set_trans(Tween::TRANS_CUBIC)
    ->set_ease(Tween::EASE_IN_OUT);
  mtw->tween_property(model, NodePath("scale"), Vector3(base_scale.x * 0.72f, base_scale.y * 1.14f, base_scale.z * 0.72f), duration)
    ->set_delay(delay)
    ->set_trans(Tween::TRANS_SINE)
    ->set_ease(Tween::EASE_IN);

  const Color dust_clear(dust_color.r, dust_color.g, dust_color.b, 0.f);
  for (Ref<StandardMaterial3D> & mat : mats)
  {
    mtw->tween_property(mat.ptr(), NodePath("emission"), glow_color, duration * 0.35f)
      ->set_delay(delay);
    mtw->tween_property(mat.ptr(), NodePath("emission_energy_multiplier"), 1.85f, duration * 0.40f)
      ->set_delay(delay)
      ->set_trans(Tween::TRANS_SINE)
      ->set_ease(Tween::EASE_OUT);
    mtw->tween_property(mat.ptr(), NodePath("emission_energy_multiplier"), 0.f, duration * 0.56f)
      ->from(1.85f)
      ->set_delay(delay + duration * 0.42f)
      ->set_trans(Tween::TRANS_QUAD)
      ->set_ease(Tween::EASE_IN);
    mtw->tween_property(mat.ptr(), NodePath("albedo_color"), dust_clear, duration * 0.88f)
      ->set_delay(delay + duration * 0.12f)
      ->set_trans(Tween::TRANS_QUAD)
      ->set_ease(Tween::EASE_IN);
  }
  mtw->chain()->tween_callback(Callable(model, "set_visible").bind(false));

  for (MeshInstance3D * mi : mesh_nodes)
  {
    Ref<Tween> st = mi->create_tween();
    st->tween_interval(delay + duration * 0.25f);
    st->tween_callback(Callable(mi, "set_cast_shadows_setting").bind(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF));
  }

  // 2. Spawn a multi-layered rising dust/ash column in the level host so particles keep drifting
  // into the sky even after the boss model disappears or frees itself.
  Node3D * dust_root = memnew(Node3D);
  host->add_child(dust_root);
  dust_root->set_global_position(base_pos + Vector3(0.f, body_height * 0.42f, 0.f));

  const Vector3 box_extents(body_radius * 0.65f, body_height * 0.42f, body_radius * 0.65f);

  auto add_dust_layer = [&](SpriteKind kind, const Color & c0, const Color & c1, int amount, float sprite_size, float lifetime, float speed, float upward_gravity, float spread, bool additive) {
    CPUParticles3D * p = create_sprite_particles(kind, c0, c1, amount, sprite_size, lifetime, speed, upward_gravity, additive, 0.f);
    p->set_emission_shape(CPUParticles3D::EMISSION_SHAPE_BOX);
    p->set_emission_box_extents(box_extents);
    p->set_direction(Vector3(0.f, 1.f, 0.f));
    p->set_spread(spread);
    p->set_param_curve(CPUParticles3D::PARAM_SCALE, make_puff_scale_curve(0.35f, 1.15f, 1.45f));
    p->set_param_min(CPUParticles3D::PARAM_DAMPING, 0.5f);
    p->set_param_max(CPUParticles3D::PARAM_DAMPING, 1.15f);
    p->set_emitting(false);
    dust_root->add_child(p);
    return p;
  };

  CPUParticles3D * ash_puffs = add_dust_layer(
    SpriteKind::SmokePuff,
    Color(dust_color.r, dust_color.g, dust_color.b, 0.78f),
    Color(dust_color.r * 0.65f, dust_color.g * 0.65f, dust_color.b * 0.65f, 0.f),
    88,
    0.76f,
    2.45f,
    2.1f,
    1.85f,
    28.f,
    false);

  CPUParticles3D * spirit_wisps = add_dust_layer(
    SpriteKind::SmokeWisp,
    Color(glow_color.r, glow_color.g, glow_color.b, 0.58f),
    Color(dust_color.r * 0.5f, dust_color.g * 0.5f, dust_color.b * 0.5f, 0.f),
    58,
    0.66f,
    2.55f,
    2.6f,
    2.3f,
    34.f,
    true);

  CPUParticles3D * fine_motes = add_dust_layer(
    SpriteKind::SoftGlow,
    Color(glow_color.r, glow_color.g, glow_color.b, 0.92f),
    Color(dust_color.r, dust_color.g, dust_color.b, 0.f),
    105,
    0.20f,
    2.85f,
    3.1f,
    2.7f,
    42.f,
    true);

  const float emit_start = MAX(0.f, delay * 0.55f);
  const float emit_end = delay + duration * 0.94f;
  const float total_life = emit_end + 3.4f;

  // Rise the dust emitter column right along with the ascending boss silhouette.
  Ref<Tween> dtw = dust_root->create_tween()->set_parallel(true);
  dtw->tween_property(dust_root, NodePath("position:y"), base_pos.y + body_height * 0.42f + rise_height, duration)
    ->set_delay(delay)
    ->set_trans(Tween::TRANS_CUBIC)
    ->set_ease(Tween::EASE_IN_OUT);

  for (CPUParticles3D * layer : {ash_puffs, spirit_wisps, fine_motes})
  {
    Ref<Tween> ltw = layer->create_tween();
    ltw->tween_interval(emit_start);
    ltw->tween_callback(Callable(layer, "set_emitting").bind(true));
    ltw->tween_interval(MAX(0.1f, emit_end - emit_start));
    ltw->tween_callback(Callable(layer, "set_emitting").bind(false));
  }

  // Final upward dispersion puff at peak altitude right as the silhouette finishes vanishing.
  CPUParticles3D * peak_puff = add_dust_layer(
    SpriteKind::SmokePuff,
    Color(dust_color.r, dust_color.g, dust_color.b, 0.72f),
    Color(dust_color.r * 0.55f, dust_color.g * 0.55f, dust_color.b * 0.55f, 0.f),
    36,
    0.92f,
    2.2f,
    3.4f,
    2.2f,
    68.f,
    false);
  peak_puff->set_one_shot(true);
  peak_puff->set_explosiveness_ratio(0.88f);
  Ref<Tween> peak_tw = peak_puff->create_tween();
  peak_tw->tween_interval(emit_end);
  peak_tw->tween_callback(Callable(peak_puff, "set_emitting").bind(true));

  // Soft rising light glow that swells as the boss dissolves into dust and fades away.
  OmniLight3D * dissolve_light = memnew(OmniLight3D);
  dissolve_light->set_color(glow_color);
  dissolve_light->set_param(Light3D::PARAM_ENERGY, 0.f);
  dissolve_light->set_param(Light3D::PARAM_RANGE, 12.f);
  dissolve_light->set_param(Light3D::PARAM_SPECULAR, 0.1f);
  dust_root->add_child(dissolve_light);

  Ref<Tween> lgt = dissolve_light->create_tween();
  lgt->tween_interval(delay);
  lgt->tween_property(dissolve_light, NodePath("light_energy"), 3.2f, duration * 0.45f)
    ->set_trans(Tween::TRANS_SINE)
    ->set_ease(Tween::EASE_OUT);
  lgt->tween_property(dissolve_light, NodePath("light_energy"), 0.f, duration * 0.55f)
    ->set_trans(Tween::TRANS_QUAD)
    ->set_ease(Tween::EASE_IN);

  Ref<SceneTreeTimer> cleanup_timer = host->get_tree()->create_timer(total_life);
  cleanup_timer->connect("timeout", Callable(dust_root, "queue_free"));
}

void VfxHelper::clear_cache()
{
  auto & cache = sprite_cache();
  for (Designar::nat_t i = 0; i < SPRITE_KIND_COUNT; ++i)
    cache[i].unref();
  sprite_path_cache().clear();
}
