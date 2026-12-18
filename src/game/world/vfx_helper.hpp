#pragma once

#include <godot_cpp/classes/cpu_particles3d.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/vector3.hpp>

// Self-cleaning 3D VFX spawner combining curated CC0 alpha-masked sprite textures
// (Kenney Particle Pack, Kenney Smoke Assets, Cethiel Weapon Slashes) with lightweight
// 3D meshes and CPUParticles3D. Strictly gl_compatibility-safe (no Vulkan-only compute/shaders).
namespace VfxHelper
{
enum class SpriteKind
{
  SmokePuff,
  SmokeWisp,
  SmokeRing,
  FlameWisp,
  FlameBurst,
  SparkHit,
  SparkBolt,
  FlareStar,
  SoftGlow,
  TraceStreak,
  RingSharp,
  RingGlow,
  RingSoft,
  TwirlVortex,
  MagicSeal,
  RitualRing,
  ScorchImpact,
  SlashArc,
  SlashWide,
  ClawRake,
};

enum class SlashStyle
{
  Blade,       // Fast 6-frame sweeping sword/machete crescent.
  HeavyBlade,  // Wide, double-layered heavy cleave arc.
  ClawRake,    // Triple razor claw marks (El Silbón / Güino / beasts).
  SackSweep,   // Broad heavy bone-sack / tail arc with dust smear.
  LungePierce, // Crossed 3D thrust wave + speed streaks.
};

// Releases cached VFX texture refs during GDExtension shutdown before RenderingServer exits.
void clear_cache();

// Expanding textured ground shockwave ring + subtle 3D rim (slams, quakes, screams, enrages).
void spawn_shockwave(
  godot::Node * anchor,
  const godot::Vector3 & world_pos,
  const godot::Color & color,
  float start_radius = 0.4f,
  float end_radius = 4.2f,
  float duration = 0.45f);

// Short dynamic point-light flash (impacts, elemental hits, rage, chapel rest).
void spawn_flash_light(
  godot::Node * anchor,
  const godot::Vector3 & world_pos,
  const godot::Color & color,
  float energy = 2.6f,
  float range = 6.5f,
  float duration = 0.24f);

// One-shot particle burst (upgraded to soft glowing sprites for rising auras & textured sparks).
void spawn_burst(
  godot::Node * anchor,
  const godot::Vector3 & world_pos,
  const godot::Color & start_color,
  const godot::Color & end_color,
  int amount = 22,
  float speed = 5.0f,
  float size = 0.09f,
  float lifetime = 0.55f,
  float gravity = -8.5f,
  bool rising = false);

// One-shot billboarded textured sprite burst with spin, scale fade, and additive or alpha blend.
void spawn_sprite_burst(
  godot::Node * anchor,
  const godot::Vector3 & world_pos,
  SpriteKind kind,
  const godot::Color & start_color,
  const godot::Color & end_color,
  int amount = 18,
  float speed = 4.2f,
  float sprite_size = 0.48f,
  float lifetime = 0.65f,
  float gravity = -2.5f,
  bool additive = true,
  bool ring_emit = false,
  float ring_radius = 0.8f);

// Animated 3D melee slash arc, triple claw rake, or piercing thrust wave.
void spawn_slash_arc(
  godot::Node * anchor,
  const godot::Vector3 & world_pos,
  float yaw,
  float tilt_roll,
  float radius,
  const godot::Color & color,
  SlashStyle style = SlashStyle::Blade,
  float duration = 0.24f,
  bool flip_direction = false);

// Monumental rising vortex pillar + rotating ritual ground seal + rising wisps + light.
// Used for El Silbón roar/phase shifts/death, Güino fury, Arrechera activation, and Chapel rest.
void spawn_spectral_pillar(
  godot::Node * anchor,
  const godot::Vector3 & world_pos,
  const godot::Color & core_color,
  const godot::Color & outer_color,
  float radius = 1.6f,
  float height = 6.5f,
  float duration = 1.15f,
  bool fiery = false);

// Staggered concentric sonic/howl waves (ground + elevated rings + outward wind streaks).
void spawn_sonic_rings(
  godot::Node * anchor,
  const godot::Vector3 & world_pos,
  const godot::Color & color,
  float max_radius = 7.2f,
  int ring_count = 3,
  float duration = 0.72f);

// Heavy ground impact: lingering scorch/shatter decal, double shockwave, billowing dust ring, sparks.
void spawn_ground_slam(
  godot::Node * anchor,
  const godot::Vector3 & world_pos,
  const godot::Color & accent_color,
  const godot::Color & dust_color = godot::Color(0.56f, 0.50f, 0.44f, 0.72f),
  float radius = 4.5f,
  float duration = 0.55f);

// Crisp melee/projectile impact: blazing star flare + directional sparks + optional elemental burst.
void spawn_hit_impact(
  godot::Node * anchor,
  const godot::Vector3 & world_pos,
  const godot::Vector3 & normal_dir,
  const godot::Color & color,
  float scale = 1.0f,
  bool fiery = false);

// Readable boss attack windup ground ring (pulses in place then fades before impact).
void spawn_ground_telegraph(
  godot::Node * anchor,
  const godot::Vector3 & world_pos,
  const godot::Color & color,
  float radius = 3.0f,
  float duration = 0.55f);

// Builds a persistent billboarded textured CPUParticles3D emitter for boss auras, burning ribs,
// projectile trails, or Arrechera embers. Caller owns the returned node (add_child).
godot::CPUParticles3D * create_sprite_particles(
  SpriteKind kind,
  const godot::Color & start_color,
  const godot::Color & end_color,
  int amount,
  float sprite_size,
  float lifetime,
  float speed,
  float gravity,
  bool additive = true,
  float ring_radius = 0.65f);

// Boss death banishment: after a short collapse beat, lifts the boss model into the air while
// dissolving its surfaces into ash/glow and streaming rising clouds of dust & motes skyward.
void spawn_boss_dust_dissolve(
  godot::Node * anchor,
  godot::Node3D * model,
  const godot::Color & dust_color,
  const godot::Color & glow_color,
  float rise_height = 2.6f,
  float body_radius = 1.0f,
  float body_height = 2.4f,
  float delay = 0.85f,
  float duration = 2.45f);
}
