#pragma once

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/shape_cast3d.hpp>

// A bone hurled from El Silbón's sack. Flies toward the player spinning end-over-end, impacts the
// player on contact, and shatters against level geometry or after its flight expires.
class BoneProjectile : public godot::Node3D
{
  GDCLASS(BoneProjectile, godot::Node3D)

protected:
  static void _bind_methods() {}

public:
  void launch(const godot::Vector3 & origin, const godot::Vector3 & target_point, int damage);
  void _physics_process(double delta) override;

private:
  void build_visual();
  bool blocked(const godot::Vector3 & from, const godot::Vector3 & to) const;
  bool hit_player();

  godot::Node3D * spinner = nullptr;
  godot::ShapeCast3D * hitbox = nullptr;
  godot::Vector3 velocity;
  int damage = 18;
  float life = 0.f;
  float spin = 0.f;
  bool launched = false;
};
