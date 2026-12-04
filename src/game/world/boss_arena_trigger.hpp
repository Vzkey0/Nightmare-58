#pragma once

#include <godot_cpp/classes/area3d.hpp>
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/node_path.hpp>

class PlayerController;
class SilbonEnemy;

// Crossing the threshold of El Llano's arena triggers a beat of total silence (per lore.md),
// seals the entrance barrier, and wakes El Silbón (whistle animation + boss HUD + inverted whistle).
// Automatically re-arms and opens the barrier when the player respawns or defeats El Silbón.
class BossArenaTrigger : public godot::Area3D
{
  GDCLASS(BossArenaTrigger, godot::Area3D)

protected:
  static void _bind_methods();

public:
  void _ready() override;
  void _exit_tree() override;
  void _physics_process(double delta) override;

  godot::NodePath get_boss_path() const { return boss_path; }
  void set_boss_path(const godot::NodePath & value) { boss_path = value; }

  godot::NodePath get_barrier_path() const { return barrier_path; }
  void set_barrier_path(const godot::NodePath & value) { barrier_path = value; }

  godot::NodePath get_ambient_path() const { return ambient_path; }
  void set_ambient_path(const godot::NodePath & value) { ambient_path = value; }

  float get_silence_duration() const { return silence_duration; }
  void set_silence_duration(float value) { silence_duration = value; }

private:
  void on_body_entered(godot::Node3D * body);
  SilbonEnemy * resolve_boss() const;
  void set_barrier_closed(bool closed);
  void set_silence(bool active);
  void reset_arena();

  godot::NodePath boss_path;
  godot::NodePath barrier_path;
  godot::NodePath ambient_path;
  float silence_duration = 1.6f;

  PlayerController * player = nullptr;
  uint64_t boss_id = 0;
  godot::Node3D * barrier = nullptr;
  godot::CollisionShape3D * barrier_shape = nullptr;
  godot::AudioStreamPlayer * ambient = nullptr;

  bool engaged = false;
  bool boss_started = false;
  bool cleared = false;
  bool muted_master = false;
  float silence_timer = 0.f;
  int player_respawns = 0;
};
