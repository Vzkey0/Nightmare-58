#include "bone_projectile.hpp"
#include <game/player/player_controller.hpp>
#include <game/world/vfx_helper.hpp>

#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/cpu_particles3d.hpp>
#include <godot_cpp/classes/cylinder_mesh.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/omni_light3d.hpp>
#include <godot_cpp/classes/physics_direct_space_state3d.hpp>
#include <godot_cpp/classes/physics_ray_query_parameters3d.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/sphere_shape3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/math.hpp>

using namespace godot;

namespace
{
constexpr uint32_t LEVEL_MASK = 1;
constexpr uint32_t PLAYER_MASK = 2;
constexpr float SPEED = 16.5f;
constexpr float GRAVITY = 4.2f;
constexpr float SPIN_SPEED = 14.f;
constexpr float MAX_LIFE = 3.5f;
constexpr float HIT_RADIUS = 0.3f;
const Color BONE_COLOR(0.86f, 0.82f, 0.72f);
}

void BoneProjectile::launch(const Vector3 & origin, const Vector3 & target_point, int hit_damage)
{
  damage = hit_damage;
  life = MAX_LIFE;
  spin = 0.f;
  launched = true;
  set_global_position(origin);

  const Vector3 to_target = target_point - origin;
  const float dist = to_target.length();
  const float flight_time = dist / SPEED;
  Vector3 dir = dist > 0.01f ? to_target / dist : Vector3(0.f, 0.f, 1.f);
  // Ballistic compensation so the bone arcs naturally into the player's chest.
  velocity = dir * SPEED + Vector3(0.f, 0.5f * GRAVITY * flight_time, 0.f);

  build_visual();

  Ref<SphereShape3D> shape;
  shape.instantiate();
  shape->set_radius(HIT_RADIUS);

  hitbox = memnew(ShapeCast3D);
  hitbox->set_shape(shape);
  hitbox->set_target_position(Vector3());
  hitbox->set_collision_mask(PLAYER_MASK);
  hitbox->set_enabled(false);
  add_child(hitbox);
}

void BoneProjectile::build_visual()
{
  spinner = memnew(Node3D);
  add_child(spinner);

  Ref<StandardMaterial3D> bone_mat;
  bone_mat.instantiate();
  bone_mat->set_albedo(BONE_COLOR);
  bone_mat->set_roughness(0.75f);

  // Low-poly femur: faceted shaft + two twin condyles at each end.
  Ref<CylinderMesh> shaft_mesh;
  shaft_mesh.instantiate();
  shaft_mesh->set_top_radius(0.045f);
  shaft_mesh->set_bottom_radius(0.045f);
  shaft_mesh->set_height(0.72f);
  shaft_mesh->set_radial_segments(6);
  shaft_mesh->set_rings(1);
  shaft_mesh->set_material(bone_mat);

  MeshInstance3D * shaft = memnew(MeshInstance3D);
  shaft->set_mesh(shaft_mesh);
  spinner->add_child(shaft);

  Ref<SphereMesh> knob_mesh;
  knob_mesh.instantiate();
  knob_mesh->set_radius(0.075f);
  knob_mesh->set_height(0.14f);
  knob_mesh->set_radial_segments(6);
  knob_mesh->set_rings(3);
  knob_mesh->set_material(bone_mat);

  const Vector3 knobs[4] = {
    Vector3(-0.045f, 0.36f, 0.f),
    Vector3(0.045f, 0.36f, 0.f),
    Vector3(-0.045f, -0.36f, 0.f),
    Vector3(0.045f, -0.36f, 0.f),
  };
  for (const Vector3 & offset : knobs)
  {
    MeshInstance3D * knob = memnew(MeshInstance3D);
    knob->set_mesh(knob_mesh);
    knob->set_position(offset);
    spinner->add_child(knob);
  }

  // Ghostly trailing spectral bone-mist & eerie glow so projectiles pop dramatically in El Llano.
  OmniLight3D * glow = memnew(OmniLight3D);
  glow->set_color(Color(0.75f, 0.90f, 1.f));
  glow->set_param(Light3D::PARAM_ENERGY, 1.65f);
  glow->set_param(Light3D::PARAM_RANGE, 4.2f);
  glow->set_param(Light3D::PARAM_SPECULAR, 0.f);
  add_child(glow);

  CPUParticles3D * trail = VfxHelper::create_sprite_particles(
    VfxHelper::SpriteKind::SmokeWisp,
    Color(0.82f, 0.92f, 1.f, 0.78f),
    Color(0.32f, 0.44f, 0.72f, 0.f),
    26,
    0.42f,
    0.34f,
    0.9f,
    0.45f,
    true,
    0.08f);
  add_child(trail);
}

void BoneProjectile::_physics_process(double delta_time)
{
  if (!launched)
    return;

  const float delta = static_cast<float>(delta_time);
  life -= delta;
  if (life <= 0.f)
  {
    queue_free();
    return;
  }

  velocity.y -= GRAVITY * delta;
  const Vector3 here = get_global_position();
  const Vector3 next = here + velocity * delta;

  if (blocked(here, next))
  {
    VfxHelper::spawn_hit_impact(this, here, -velocity.normalized(), Color(0.86f, 0.92f, 1.f, 0.95f), 1.15f, false);
    VfxHelper::spawn_sprite_burst(this, here, VfxHelper::SpriteKind::SmokePuff, Color(0.82f, 0.84f, 0.78f, 0.72f), Color(0.38f, 0.42f, 0.54f, 0.f), 12, 3.6f, 0.46f, 0.52f, -2.f, false);
    queue_free();
    return;
  }

  set_global_position(next);
  spin += SPIN_SPEED * delta;
  if (spinner != nullptr)
  {
    const Vector3 horiz = Vector3(velocity.x, 0.f, velocity.z);
    const float yaw = horiz.length_squared() > 0.001f ? Math::atan2(horiz.x, horiz.z) : 0.f;
    spinner->set_basis(Basis(Vector3(0, 1, 0), yaw) * Basis(Vector3(1, 0, 0), spin));
  }

  if (hit_player())
  {
    VfxHelper::spawn_hit_impact(this, next, -velocity.normalized(), Color(0.88f, 0.94f, 1.f, 1.f), 1.45f, false);
    VfxHelper::spawn_shockwave(this, next, Color(0.75f, 0.88f, 1.f, 0.72f), 0.25f, 1.8f, 0.28f);
    VfxHelper::spawn_flash_light(this, next, Color(0.82f, 0.92f, 1.f), 2.8f, 5.5f, 0.22f);
    queue_free();
  }
}

bool BoneProjectile::blocked(const Vector3 & from, const Vector3 & to) const
{
  const Ref<PhysicsRayQueryParameters3D> ray = PhysicsRayQueryParameters3D::create(from, to, LEVEL_MASK);
  return !get_world_3d()->get_direct_space_state()->intersect_ray(ray).is_empty();
}

bool BoneProjectile::hit_player()
{
  if (hitbox == nullptr)
    return false;

  hitbox->force_shapecast_update();
  for (int i = 0; i < hitbox->get_collision_count(); ++i)
  {
    PlayerController * player = Object::cast_to<PlayerController>(hitbox->get_collider(i));
    if (player != nullptr)
    {
      player->take_hit(damage, get_global_position());
      return true;
    }
  }
  return false;
}
