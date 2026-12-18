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

#include <core/ai/behavior_tree.hpp>
#include <core/ai/enemy_actions.hpp>
#include <core/progression/inflation.hpp>
#include <core/progression/loot_table.hpp>

#include "combat_target.hpp"

class PlayerController;
class StatBar;

// What sets one melee enemy apart from another; the rest of how they fight is shared.
struct MeleeProfile
{
  const char * model; // Its scene holds Model/armature_<model>/Skeleton3D/<model>.
  int max_health;
  int reward;
  float aim_height; // Where it looks from, and where the player aims at it.
  float near_range;
  float medium_range;
  float charge_min_range; // The leap needs room, or it lands past the player.
  float strike_reach;     // Where a blow ends its step, with the weapon on the player.
  // Must match the clips in its animate_*.py, or the feet slide.
  float walk_speed;
  float run_speed;
  float circle_speed;
  float back_speed;
  float run_from; // Farther than this from where it is going, it runs.
  float circle_gap_min;
  float circle_gap_max;
  EnemyAction melee[3]; // None fills the slots it does not use.
  EnemyAction charge;
  const char * alert_clip; // Played on spotting the player, or nullptr to go straight at them.
  const LootTable & (*loot)();
  // Only a boss sets the rest. Below BehaviorTree::FURY_HEALTH_RATIO it plays fury_clip once, then
  // fights with its fury attacks and its clock runs fury_haste times faster. A boss never staggers,
  // its bar is pinned at the top of the screen and beating it freezes inflation in its zone for good.
  EnemyAction fury[4] = {EnemyAction::None, EnemyAction::None, EnemyAction::None, EnemyAction::None};
  const char * fury_clip = nullptr;
  float fury_haste = 1.f;
  bool boss = false;
  Zone zone = Zone::Avenue;
};

// The body of a melee enemy: it gathers what the enemy knows, hands it to its BehaviorTree and
// carries out the answer through EnemyActions. Every instance is independent; the only thing
// they share is the player's AttackTurns, so a scene can hold any number of them.
// Each kind passes its MeleeProfile.
class MeleeEnemy : public CombatTarget
{
  GDCLASS(MeleeEnemy, CombatTarget)

protected:
  static void _bind_methods() {}

  explicit MeleeEnemy(const MeleeProfile & profile);

public:

  void _ready() override;
  void _exit_tree() override;
  void _process(double delta) override;
  void _physics_process(double delta) override;

  void take_hit(int damage, const godot::Vector3 & attacker, const godot::Vector3 & point) override;

private:
  // Only for Godot's registry, which needs every class buildable; scenes use a kind.
  MeleeEnemy();

  void think();
  void wander();
  void sense();
  void notice();
  void begin_boss_tracking();
  void enrage();
  void update_boss_hud(bool animate);
  void animate_boss_entrance();
  bool beaten() const;
  bool sees_player() const;
  void start_attack(const Decision & decision);
  void end_attack();
  void hit_player();
  void go_down(float delta);
  void fall();
  void burn(int damage);
  void pay_the_player();
  void reset();

  godot::Vector3 root_motion_step(float delta) const;
  godot::Vector3 walk_velocity();
  godot::Vector3 path_direction();
  void aim_step();
  void turn(float delta);
  void play_locomotion(const godot::Vector3 & velocity);
  void play(const godot::StringName & clip, float blend);

  const MeleeProfile & profile;
  BehaviorTree tree;
  EnemyActions actions;
  PlayerController * player = nullptr;

  godot::Node3D * model = nullptr;
  godot::AnimationPlayer * animator = nullptr;
  // By kind: the weapon (or the jaws), each forepaw, the tail and the slam on the ground. Each
  // enemy's scene has the ones its attacks use.
  static constexpr int HITBOX_COUNT = 5;
  godot::ShapeCast3D * hitboxes[HITBOX_COUNT] = {};
  godot::CPUParticles3D * dust = nullptr; // Raised by the slam.
  godot::CPUParticles3D * fury_aura = nullptr; // Boss fiery rib embers when enraged.
  godot::AudioStreamPlayer * swing_sound = nullptr;
  godot::NavigationAgent3D * navigator = nullptr;
  StatBar * boss_bar = nullptr;
  godot::Label * boss_name_label = nullptr;
  godot::Label * boss_epithet_label = nullptr;
  godot::Label * boss_phase_label = nullptr;
  godot::Polygon2D * boss_crest_rule = nullptr;
  godot::Ref<godot::StandardMaterial3D> eyes; // Local: each one's eyes flare on their own.
  godot::Ref<godot::StandardMaterial3D> core; // A boss's ribs, lit by its fury.

  godot::Vector3 to_player;
  godot::Vector3 last_seen;
  godot::Vector3 spawn_point;
  godot::Vector3 wander_target;
  EnemyContext context{1.f, DistanceRange::Far, false, false, false, false};
  BehaviorAction intent = BehaviorAction::Watch;

  float facing_yaw = 0.f;
  float spawn_yaw = 0.f;
  float vertical_speed = 0.f;
  float distance = 0.f;
  float think_time = 0.f;
  float sight_time = 0.f;
  float lost_time = 0.f;
  float attack_wait = 0.f;
  float charge_wait = 0.f;
  float circle_time = 0.f;
  float wander_time = 0.f; // The pause before the next stroll, or what is left of the current one.
  float circle_side = 1.f;
  float alert_time = 0.f;
  float circle_gap = 3.f; // Each one keeps its own distance, so they spread around the player.
  float step_scale = 1.f;
  bool has_turn = false;
  float applied_slow = 1.f; // The chill already folded into the clip speed.
  bool wandering = false;
  bool enraged = false;
  float hud_clock = 0.f;
  float boss_fight_time = 0.f;
  int boss_start_damage = 0;
  int boss_start_deaths = 0;
  int boss_fight_deaths = 0;
  bool boss_fight_active = false;
  float death_timer = 0.f;
  int struck_window = -1; // The blow of the current attack that already hit.
  int player_respawns = 0;

  godot::NodePath root_path;
  godot::Ref<godot::Animation> motion_animation;
  int motion_track = -1;

  godot::StringName idle_clip = "idle";
  godot::StringName walk_clip = "walk";
  godot::StringName run_clip = "run";
  godot::StringName walk_back_clip = "walk_back";
  godot::StringName strafe_left_clip = "strafe_left";
  godot::StringName strafe_right_clip = "strafe_right";
  godot::StringName hurt_clip = "hurt";
  godot::StringName death_clip = "death";
  godot::StringName current_clip;
};
