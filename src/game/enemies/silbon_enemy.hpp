#pragma once

#include <godot_cpp/classes/animation.hpp>
#include <godot_cpp/classes/animation_player.hpp>
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/cpu_particles3d.hpp>
#include <godot_cpp/classes/label.hpp>
#include <godot_cpp/classes/navigation_agent3d.hpp>
#include <godot_cpp/classes/polygon2d.hpp>
#include <godot_cpp/classes/shape_cast3d.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <core/ai/enemy_actions.hpp>
#include <core/ai/silbon_ai.hpp>
#include <core/progression/inflation.hpp>

#include "combat_target.hpp"

class PlayerController;
class StatBar;

// El Silbón, Chapter 1 final boss: a 3.4 m gaunt giant carrying his father's bones.
// Uses SilbonAI (DeSiGNAR FixedHeap + 3 escalating phases), bone projectiles, radial scream AoE,
// boss HUD with phase feedback, and the folklore inverted whistle (louder when far, faint when near).
class SilbonEnemy : public CombatTarget
{
  GDCLASS(SilbonEnemy, CombatTarget)

protected:
  static void _bind_methods();

public:
  SilbonEnemy();

  void _ready() override;
  void _exit_tree() override;
  void _process(double delta) override;
  void _physics_process(double delta) override;

  bool get_wait_for_trigger() const { return wait_for_trigger; }
  void set_wait_for_trigger(bool value) { wait_for_trigger = value; }
  bool is_triggered() const { return triggered; }
  void trigger_encounter();
  void prepare_cinematic_pose(const godot::Vector3 & look_at_point);
  void play_cinematic_clip(const godot::StringName & clip, float blend = 0.12f);
  void set_cinematic_eye_flare(bool active, float energy = 9.5f);
  void start_battle_from_intro(bool music_already_started = false, bool skipped = false);
  int reward_lochas() const;
  int current_phase() const { return static_cast<int>(ai.phase()); }
  float health_ratio() const { return health.ratio(); }
  float target_distance() const { return distance; }
  const SilbonAI & brain() const { return ai; }
  void sync_adaptive_profile();

  void take_hit(int damage, const godot::Vector3 & attacker, const godot::Vector3 & point) override;

private:
  enum class MoveIntent { Watch, Approach, Circle, Investigate };

  void think();
  void sense();
  void notice();
  void begin_boss_tracking();
  void start_enrage();
  void start_attack(EnemyAction action);
  void end_attack();
  void handle_attack_windows(float delta);
  void hit_player_with(godot::ShapeCast3D * hitbox, int window, int damage);
  void launch_bone();
  void update_whistle(float real_delta);
  void update_phase_hud(bool animate);
  void update_phase_aura();
  godot::Color phase_vfx_color() const;
  void fall();
  void go_down(float delta);
  void burn(int damage);
  void pay_the_player();
  bool beaten() const;
  bool sees_player() const;
  void reset();

  godot::Vector3 root_motion_step(float delta) const;
  godot::Vector3 walk_velocity();
  godot::Vector3 path_direction();
  void aim_step();
  void turn(float delta);
  void play_locomotion(const godot::Vector3 & velocity);
  void play(const godot::StringName & clip, float blend);

  SilbonAI ai;
  EnemyActions actions;
  PlayerController * player = nullptr;

  godot::Node3D * model = nullptr;
  godot::AnimationPlayer * animator = nullptr;
  godot::Node3D * claw_bone = nullptr;
  godot::ShapeCast3D * claw_hitbox = nullptr;
  godot::ShapeCast3D * sack_hitbox = nullptr;
  godot::ShapeCast3D * slam_hitbox = nullptr;
  godot::ShapeCast3D * scream_hitbox = nullptr;
  godot::CPUParticles3D * slam_dust = nullptr;
  godot::CPUParticles3D * scream_wave = nullptr;
  godot::CPUParticles3D * phase_aura = nullptr;
  godot::CPUParticles3D * phase_sparks = nullptr;
  godot::AudioStreamPlayer * whistle_sound = nullptr;
  godot::AudioStreamPlayer * claw_sound = nullptr;
  godot::AudioStreamPlayer * sack_sound = nullptr;
  godot::AudioStreamPlayer * throw_sound = nullptr;
  godot::AudioStreamPlayer * scream_sound = nullptr;
  godot::NavigationAgent3D * navigator = nullptr;
  StatBar * boss_bar = nullptr;
  godot::Label * name_label = nullptr;
  godot::Label * epithet_label = nullptr;
  godot::Label * phase_label = nullptr;
  godot::Polygon2D * crest_rule = nullptr;
  godot::Ref<godot::StandardMaterial3D> eyes;

  godot::Vector3 to_player;
  godot::Vector3 last_seen;
  godot::Vector3 spawn_point;
  MoveIntent intent = MoveIntent::Watch;

  bool wait_for_trigger = false;
  bool triggered = false;
  bool aware = false;
  bool sees_target = false;
  bool has_turn = false;
  bool enrage_roared = false;
  bool bone_thrown = false;
  bool eye_override = false;
  bool cinematic_pose_active = false;
  float eye_override_energy = 9.5f;
  float hud_clock = 0.f;
  float boss_fight_time = 0.f;
  int boss_start_damage = 0;
  int boss_start_deaths = 0;
  int boss_fight_deaths = 0;
  bool boss_fight_active = false;
  int struck_window = -1;
  int player_respawns = 0;

  float facing_yaw = 0.f;
  float spawn_yaw = 0.f;
  float vertical_speed = 0.f;
  float distance = 0.f;
  float think_time = 0.f;
  float sight_time = 0.f;
  float lost_time = 0.f;
  float attack_wait = 0.f;
  float circle_time = 0.f;
  float circle_side = 1.f;
  float whistle_cooldown = 0.f;
  float adapt_sync_timer = 0.f;
  float death_timer = 0.f;
  float step_scale = 1.f;
  float applied_slow = 1.f;

  godot::NodePath root_path;
  godot::Ref<godot::Animation> motion_animation;
  int motion_track = -1;

  godot::StringName idle_clip = "idle";
  godot::StringName walk_clip = "walk";
  godot::StringName run_clip = "run";
  godot::StringName walk_back_clip = "walk_back";
  godot::StringName strafe_left_clip = "strafe_left";
  godot::StringName strafe_right_clip = "strafe_right";
  godot::StringName whistle_clip = "whistle";
  godot::StringName enrage_clip = "enrage";
  godot::StringName death_clip = "death";
  godot::StringName current_clip;
};
