#include "melee_enemy.hpp"
#include "entity_distance.hpp"
#include <game/player/player_controller.hpp>
#include <game/ui/stat_bar.hpp>

#include <game/common/safe_guard.hpp>
#include <game/world/boss_records_file.hpp>
#include <game/world/loot_pickup.hpp>
#include <game/world/music_manager.hpp>
#include <game/world/vfx_helper.hpp>

#include <godot_cpp/classes/mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/physics_direct_space_state3d.hpp>
#include <godot_cpp/classes/physics_ray_query_parameters3d.hpp>
#include <godot_cpp/classes/property_tweener.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/tween.hpp>
#include <godot_cpp/classes/world3d.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <initializer_list>

using namespace godot;

namespace
{
const Vector3 UP(0, 1, 0);
const Vector3 MODEL_FORWARD(0, 0, 1);
const Vector3 PLAYER_CHEST(0, 1.2f, 0);
constexpr float PI = static_cast<float>(Math::PI);
constexpr uint32_t LEVEL_MASK = 1;
// The same as the enemy scenes: they block each other, and the player's Hitbox finds them.
constexpr uint32_t BODY_LAYERS = 12;
constexpr uint32_t BODY_MASK = 11;

constexpr float GRAVITY = 18.f;

// J-005: ten looks a second are for acting like something alive; the tree itself costs nothing.
constexpr float THINK_TIME = 0.1f;
constexpr float THINK_JITTER = 0.03f;
constexpr float REACTION_MIN = 0.2f; // On noticing the player or finishing an action.
constexpr float REACTION_MAX = 0.35f;
constexpr float SIGHT_TIME = 0.2f; // A ray is the costly part of a look, so it is the rarest.

constexpr float SIGHT_RANGE_SQUARED = 15.f * 15.f;
constexpr float HEARING_RANGE_SQUARED = 3.5f * 3.5f; // Notices someone close from any side.
constexpr float SIGHT_COS = 0.2f;                    // About 78 degrees to each side.
constexpr float LOST_TIME = 3.f;
constexpr float SEARCH_TIME = 8.f; // Gives up this long after losing the player.
constexpr float ARRIVE_SQUARED = 0.6f * 0.6f;
constexpr float MIN_PATH_STEP_SQUARED = 0.1f * 0.1f;

constexpr float RANGE_MARGIN = 0.4f;

constexpr float ACCELERATION = 9.f;
constexpr float DECELERATION = 12.f;
constexpr float CIRCLE_SWITCH_MIN = 1.6f;
constexpr float CIRCLE_SWITCH_MAX = 4.f;
constexpr float CIRCLE_IN_OUT = 1.5f;

// Unaware, it strolls around its post with pauses in between, so it looks and turns like
// something alive and can catch the player from any side.
constexpr float WANDER_RADIUS = 4.f;
constexpr float WANDER_PAUSE_MIN = 2.f;
constexpr float WANDER_PAUSE_MAX = 5.f;
constexpr float WANDER_GIVE_UP = 6.f; // A point it cannot reach is not worth more than this.

constexpr float TURN_RATE = 6.f;
constexpr float TRACK_RATE = 3.2f;

constexpr float WAIT_MIN = 0.5f;
constexpr float WAIT_MAX = 1.4f;
constexpr float CHARGE_WAIT = 6.f;

constexpr float HURT_PUSH = 2.2f;

constexpr float EYE_REST = 1.3f;
constexpr float EYE_FLARE = 7.f;
const Color CORE_GLOW(1.f, 0.32f, 0.08f);
constexpr float CORE_ENERGY = 4.f;

constexpr float BLEND_MOVE = 0.2f;
constexpr float BLEND_ACTION = 0.1f;
constexpr float MIN_STRIDE = 0.15f;
constexpr float MIN_STRIDE_SCALE = 0.55f;
constexpr float MAX_STRIDE_SCALE = 1.6f;

constexpr MeleeProfile NO_PROFILE{};

template <typename Actions>
BehaviorTree::AttackQueue attacks_of(const Actions & actions)
{
  BehaviorTree::AttackQueue attacks;
  for (const EnemyAction action : actions)
    if (action != EnemyAction::None)
      attacks.put(Attack{static_cast<int>(action)});
  return attacks;
}

const StringName & attack_clip(EnemyAction action)
{
  // In EnemyAction order. The dog's leap has the same clip name as the skeleton's lunge.
  static const StringName CLIPS[] = {
    "attack_chop",      "attack_sweep",     "attack_lunge",     "attack_bite",       "attack_pounce",
    "attack_rake",      "attack_snap",      "attack_lunge",     "attack_thrash",     "attack_maul",
    "attack_crunch",    "attack_whirl",     "attack_crash",     "attack_frenzy",     "attack_quake",
    "attack_rake",      "attack_sack_slam", "attack_sack_sweep","attack_lunge",      "attack_bone_throw",
    "attack_scream",    "attack_flurry",
  };
  return CLIPS[static_cast<int>(action)];
}

// Under the Skeleton3D, in the order of the hitbox bits below.
const char * const HITBOX_PATHS[] = {"WeaponBone/Hitbox", "PawBoneL/Hitbox", "PawBoneR/Hitbox", "TailBone/Hitbox", "Slam"};
constexpr int WEAPON = 1;
constexpr int PAWS = 2 | 4;
constexpr int TAIL = 8;
constexpr int SLAM = 16;

int strikes_with(EnemyAction action)
{
  switch (action)
  {
    case EnemyAction::Maul: return PAWS;
    case EnemyAction::Frenzy: return PAWS | WEAPON;
    case EnemyAction::Whirl: return TAIL;
    case EnemyAction::Crash:
    case EnemyAction::Quake: return SLAM;
    default: return WEAPON;
  }
}

float damp(float rate, float delta)
{
  return 1.f - Math::exp(-rate * delta);
}
}

MeleeEnemy::MeleeEnemy()
  : MeleeEnemy(NO_PROFILE)
{
}

MeleeEnemy::MeleeEnemy(const MeleeProfile & profile)
  : profile(profile),
    tree(BehaviorTree::skeleton(attacks_of(profile.fury), attacks_of(profile.melee),
                                attacks_of(std::initializer_list<EnemyAction>{profile.charge})))
{
  health = Health(profile.max_health);
  aim_height = profile.aim_height;
  pinned_bar = profile.boss;
}

void MeleeEnemy::_ready()
{
  ready_target();
  player = Object::cast_to<PlayerController>(get_tree()->get_first_node_in_group("player"));
  model = get_node<Node3D>("Model");
  animator = get_node<AnimationPlayer>("Model/AnimationPlayer");
  const String model_name(profile.model);
  const String skeleton = "Model/armature_" + model_name + String("/Skeleton3D/");
  for (int i = 0; i < HITBOX_COUNT; ++i)
    hitboxes[i] = Object::cast_to<ShapeCast3D>(get_node_or_null(NodePath(skeleton + String(HITBOX_PATHS[i]))));
  dust = Object::cast_to<CPUParticles3D>(get_node_or_null(NodePath(skeleton + String("Slam/Dust"))));
  swing_sound = get_node<AudioStreamPlayer>("Swing");
  navigator = get_node<NavigationAgent3D>("Navigator");
  if (profile.boss)
  {
    boss_bar = Object::cast_to<StatBar>(get_node_or_null("BarLayer/HealthBar"));
    boss_name_label = Object::cast_to<Label>(get_node_or_null("BarLayer/HealthBar/Name"));
    boss_epithet_label = Object::cast_to<Label>(get_node_or_null("BarLayer/HealthBar/Epithet"));
    boss_phase_label = Object::cast_to<Label>(get_node_or_null("BarLayer/HealthBar/PhaseLabel"));
    boss_crest_rule = Object::cast_to<Polygon2D>(get_node_or_null("BarLayer/HealthBar/CrestRule"));

    fury_aura = VfxHelper::create_sprite_particles(
      VfxHelper::SpriteKind::FlameWisp,
      Color(1.f, 0.44f, 0.10f, 0.85f),
      Color(0.52f, 0.08f, 0.04f, 0.f),
      32,
      0.72f,
      1.05f,
      2.2f,
      1.6f,
      true,
      0.95f);
    fury_aura->set_position(Vector3(0.f, 1.15f, 0.f));
    fury_aura->set_emitting(false);
    add_child(fury_aura);
  }
  spawn_point = last_seen = get_global_position();

  // Placed with a rotation in the scene, which moves to the model as with the player.
  facing_yaw = spawn_yaw = get_rotation().y;
  set_rotation(Vector3());
  model->set_rotation(Vector3(0, facing_yaw, 0));

  root_path = NodePath("armature_" + model_name + String("/Skeleton3D:root"));
  animator->set_root_motion_track(root_path);

  MeshInstance3D * body = get_node<MeshInstance3D>(skeleton + model_name);
  const Ref<Mesh> mesh = body->get_mesh();
  for (int surface = 0; surface < mesh->get_surface_count(); ++surface)
  {
    const Ref<StandardMaterial3D> material = mesh->surface_get_material(surface);
    if (material.is_valid() && material->get_name() == "eye_glow")
    {
      eyes = material->duplicate();
      body->set_surface_override_material(surface, eyes);
    }
    else if (material.is_valid() && material->get_name() == "core" && profile.fury_clip != nullptr)
    {
      core = material->duplicate();
      body->set_surface_override_material(surface, core);
    }
  }

  // Started apart, so a group placed together does not look and ray on the same tick.
  think_time = UtilityFunctions::randf_range(0.f, THINK_TIME);
  sight_time = UtilityFunctions::randf_range(0.f, SIGHT_TIME);
  circle_gap = UtilityFunctions::randf_range(profile.circle_gap_min, profile.circle_gap_max);
  circle_side = UtilityFunctions::randf() < 0.5f ? -1.f : 1.f;
  wander_time = UtilityFunctions::randf_range(0.f, WANDER_PAUSE_MAX);
  update_boss_hud(false);
  play(idle_clip, 0.f);
  animator->seek(UtilityFunctions::randf_range(0.f, 4.f));
  if (beaten())
    queue_free();
}

void MeleeEnemy::_exit_tree()
{
  end_attack();
}

void MeleeEnemy::_process(double delta)
{
  const float dt = static_cast<float>(delta);
  hud_clock += dt;
  update_health_bar(dt);
  if (eyes.is_valid() && !health.dead())
    eyes->set_emission_energy_multiplier(actions.winding_up() ? EYE_FLARE : EYE_REST);
  if (profile.boss && fighting && !health.dead() && enraged)
  {
    const float pulse = 0.5f + 0.5f * Math::sin(hud_clock * 5.6f);
    if (boss_name_label != nullptr)
      boss_name_label->add_theme_color_override("font_color", Color(1.f, 0.86f - pulse * 0.24f, 0.62f - pulse * 0.26f, 1.f));
    if (boss_crest_rule != nullptr)
      boss_crest_rule->set_color(Color(1.f, 0.28f + pulse * 0.20f, 0.08f + pulse * 0.06f, 0.98f));
  }
}

void MeleeEnemy::_physics_process(double delta_time)
{
  const float real_delta = static_cast<float>(delta_time);
  if (player == nullptr)
    return;
  if (player_respawns != player->respawn_count())
    reset();

  const int burned = statuses.update(real_delta);
  if (burned > 0)
    burn(burned);
  // Chilled, its own clock runs slow: actions, timers, steps and clips alike. Fury runs it fast.
  const float slow = statuses.slow_scale() * (enraged ? profile.fury_haste : 1.f);
  const float delta = real_delta * slow;
  animator->set_speed_scale(animator->get_speed_scale() / applied_slow);

  const EnemyAction before = actions.current();
  if (actions.update(delta) && before < EnemyAction::None)
  {
    end_attack();
    attack_wait = UtilityFunctions::randf_range(WAIT_MIN, WAIT_MAX);
  }
  attack_wait = MAX(attack_wait - delta, 0.f);
  charge_wait = MAX(charge_wait - delta, 0.f);
  circle_time -= delta;
  wander_time -= delta;
  alert_time -= delta;

  if (actions.current() == EnemyAction::Dead)
  {
    applied_slow = 1.f;
    go_down(real_delta);
    return;
  }

  if (profile.boss && fighting && !health.dead())
    boss_fight_time += real_delta;

  think_time -= delta;
  sight_time -= delta;
  if (!actions.busy() && alert_time <= 0.f && think_time <= 0.f)
    think();

  Vector3 velocity = get_velocity();
  velocity.y = 0.f;
  if (actions.attacking())
  {
    if (actions.tracking())
      aim_step();
    if (actions.hitting())
      hit_player();
    velocity = root_motion_step(delta).rotated(UP, facing_yaw) * step_scale / real_delta;
    const int window = actions.window();
    if (window >= 0 && EnemyActions::window_at(EnemyActions::timing(actions.current()), actions.elapsed() - delta) != window)
    {
      const int strike = strikes_with(actions.current());
      const Vector3 fwd = MODEL_FORWARD.rotated(UP, facing_yaw);
      if (strike == SLAM)
      {
        if (profile.boss)
          MusicManager::play_sfx(this, "res://audio/sfx/guino_quake.ogg", -1.5f, 0.94f, 1.06f);
        else
          swing_sound->play();
        if (dust != nullptr)
          dust->restart();
        const Vector3 slam_pos = hitboxes[4] != nullptr ? hitboxes[4]->get_global_position() : (get_global_position() + fwd * 1.8f);
        const Vector3 ground_pos(slam_pos.x, get_global_position().y, slam_pos.z);
        const Color slam_col = enraged ? Color(1.f, 0.24f, 0.08f, 0.96f) : Color(1.f, 0.52f, 0.18f, 0.90f);
        VfxHelper::spawn_ground_slam(this, ground_pos, slam_col, Color(0.46f, 0.38f, 0.32f, 0.78f), enraged ? 5.4f : 4.6f, 0.52f);
        if (enraged)
          VfxHelper::spawn_sprite_burst(this, ground_pos + Vector3(0.f, 0.35f, 0.f), VfxHelper::SpriteKind::FlameBurst, Color(1.f, 0.58f, 0.14f, 0.95f), Color(0.65f, 0.10f, 0.04f, 0.f), 22, 6.4f, 0.72f, 0.62f, 1.8f, true, true, 1.8f);
      }
      else
      {
        swing_sound->play();
        const Color arc_col = profile.boss
          ? (enraged ? Color(1.f, 0.26f, 0.08f, 0.96f) : Color(1.f, 0.56f, 0.22f, 0.88f))
          : Color(0.92f, 0.82f, 0.64f, 0.78f);
        const Vector3 center = get_global_position() + Vector3(0.f, profile.aim_height * 0.78f, 0.f) + fwd * (profile.boss ? 1.35f : 0.75f);
        if (strike == TAIL)
        {
          VfxHelper::spawn_slash_arc(this, center, facing_yaw, 0.06f, 2.85f, arc_col, VfxHelper::SlashStyle::SackSweep, 0.30f, false);
          VfxHelper::spawn_sprite_burst(this, get_global_position() + Vector3(0.f, 0.25f, 0.f), VfxHelper::SpriteKind::SmokePuff, Color(0.52f, 0.44f, 0.38f, 0.62f), Color(0.24f, 0.20f, 0.18f, 0.f), 14, 4.2f, 0.65f, 0.62f, -1.2f, false, true, 1.4f);
        }
        else if ((strike & PAWS) != 0)
        {
          const bool alt = (window % 2) == 1;
          VfxHelper::spawn_slash_arc(this, center, facing_yaw, alt ? -0.44f : 0.44f, profile.boss ? 2.15f : 1.15f, arc_col, VfxHelper::SlashStyle::ClawRake, 0.24f, alt);
          if (profile.boss)
            VfxHelper::spawn_flash_light(this, center, arc_col, enraged ? 2.8f : 1.9f, 6.5f, 0.18f);
        }
        else if (actions.current() == EnemyAction::Lunge || actions.current() == EnemyAction::Pounce || actions.current() == EnemyAction::Leap)
        {
          VfxHelper::spawn_slash_arc(this, center, facing_yaw, 0.f, profile.boss ? 2.0f : 1.25f, arc_col, VfxHelper::SlashStyle::LungePierce, 0.24f, false);
        }
        else
        {
          const VfxHelper::SlashStyle st = profile.boss ? VfxHelper::SlashStyle::ClawRake : VfxHelper::SlashStyle::Blade;
          VfxHelper::spawn_slash_arc(this, center, facing_yaw, 0.25f, profile.boss ? 1.85f : 1.15f, arc_col, st, 0.22f, false);
        }
      }
    }
  }
  else if (actions.busy() || alert_time > 0.f)
    velocity = velocity.move_toward(Vector3(), DECELERATION * delta);
  else
  {
    const Vector3 wanted = walk_velocity() * slow;
    velocity = velocity.move_toward(wanted, (wanted.is_zero_approx() ? DECELERATION : ACCELERATION) * delta);
    play_locomotion(velocity);
  }

  turn(delta);
  vertical_speed = is_on_floor() ? 0.f : vertical_speed - GRAVITY * real_delta;
  velocity.y = vertical_speed;
  set_velocity(velocity);
  move_and_slide();

  // Every clip speed set above is for a warm body; the chill scales whichever is playing.
  applied_slow = slow;
  animator->set_speed_scale(animator->get_speed_scale() * slow);
}

void MeleeEnemy::think()
{
  think_time = THINK_TIME + UtilityFunctions::randf_range(-THINK_JITTER, THINK_JITTER);
  const bool was_aware = context.aware;
  sense();
  // Give the enemy its reaction/alert beat to turn toward the player before swinging.
  if (alert_time > 0.f || (!was_aware && context.aware))
    return;
  if (!enraged && profile.fury_clip != nullptr && context.aware && health.ratio() < BehaviorTree::FURY_HEALTH_RATIO)
  {
    enrage();
    return;
  }
  const Decision decision = tree.decide(context);
  if (decision.attack_id != BehaviorTree::NO_ATTACK)
  {
    const Vector3 flat = to_player.slide(UP);
    const bool aimed = flat.length_squared() < 0.01f ||
                       flat.normalized().dot(MODEL_FORWARD.rotated(UP, facing_yaw)) >= 0.55f;
    if (!aimed)
    {
      wandering = false;
      intent = BehaviorAction::Watch;
      return;
    }
    wandering = false;
    intent = decision.action;
    tree.commit(decision);
    start_attack(decision);
    return;
  }
  intent = decision.action;
  if (intent == BehaviorAction::Watch)
    wander();
  else
    wandering = false;
  if (intent == BehaviorAction::Approach)
    navigator->set_target_position(player->get_global_position());
  else if (intent == BehaviorAction::Investigate)
    navigator->set_target_position(last_seen);
}

void MeleeEnemy::wander()
{
  if (wandering)
  {
    const bool arrived = (wander_target - get_global_position()).slide(UP).length_squared() < ARRIVE_SQUARED;
    if (arrived || navigator->is_navigation_finished() || wander_time <= 0.f)
    {
      wandering = false;
      wander_time = UtilityFunctions::randf_range(WANDER_PAUSE_MIN, WANDER_PAUSE_MAX);
    }
    return;
  }
  if (wander_time > 0.f)
    return;

  const float angle = UtilityFunctions::randf_range(0.f, 2.f * PI);
  const float radius = UtilityFunctions::randf_range(1.f, WANDER_RADIUS);
  wander_target = spawn_point + Vector3(Math::cos(angle), 0.f, Math::sin(angle)) * radius;
  navigator->set_target_position(wander_target);
  wandering = true;
  wander_time = WANDER_GIVE_UP;
}

void MeleeEnemy::sense()
{
  const Vector3 here = get_global_position();
  const Vector3 target = player->get_global_position();
  to_player = target - here;
  const float squared = entity_distance_squared(here, target);
  distance = Math::sqrt(squared);
  context.health_ratio = health.ratio();
  context.range = classify_distance(distance, profile.near_range, profile.medium_range, RANGE_MARGIN, context.range);

  if (player->is_dead())
  {
    context.aware = false;
    lost_time = 0.f;
    return;
  }

  if (sight_time <= 0.f)
  {
    sight_time = SIGHT_TIME;
    const bool ahead = to_player.slide(UP).normalized().dot(MODEL_FORWARD.rotated(UP, facing_yaw)) > SIGHT_COS;
    const bool can_notice = context.aware || squared < HEARING_RANGE_SQUARED || ahead;
    const bool seen = squared < SIGHT_RANGE_SQUARED && can_notice && sees_player();
    if (seen && !context.aware)
      notice();
    context.aware = context.aware || seen;
    lost_time = seen ? 0.f : lost_time + SIGHT_TIME;
    if (seen)
      last_seen = target;
  }

  context.sees_player = lost_time < LOST_TIME;
  if (lost_time > SEARCH_TIME)
  {
    context.aware = false;
    last_seen = spawn_point;
  }

  fighting = context.aware;
  context.charge_ready = charge_wait == 0.f && distance >= profile.charge_min_range;
  context.can_attack = attack_wait == 0.f && (has_turn || player->attack_turns().available());
}

void MeleeEnemy::begin_boss_tracking()
{
  if (!profile.boss || boss_fight_active || player == nullptr)
    return;
  boss_fight_active = true;
  boss_fight_time = 0.f;
  boss_start_damage = player->combat_profile_data().damage_taken;
  boss_start_deaths = player->progress().deaths();
}

// The first look at the player: a pause to react, or first a warning if it has one.
void MeleeEnemy::notice()
{
  wandering = false;
  think_time = UtilityFunctions::randf_range(REACTION_MIN, REACTION_MAX);
  if (profile.boss)
  {
    begin_boss_tracking();
    MusicManager::start_boss(this, "res://audio/music/boss_guino.ogg", -6.5f, 0.7f);
    MusicManager::play_sfx(this, "res://audio/sfx/guino_roar.ogg", -1.5f, 0.96f, 1.04f);
    update_boss_hud(false);
    animate_boss_entrance();
    VfxHelper::spawn_sonic_rings(this, get_global_position(), Color(1.f, 0.46f, 0.16f, 0.84f), 5.8f, 2, 0.62f);
    VfxHelper::spawn_sprite_burst(this, get_global_position() + Vector3(0.f, 0.3f, 0.f), VfxHelper::SpriteKind::SmokePuff, Color(0.55f, 0.44f, 0.36f, 0.65f), Color(0.24f, 0.20f, 0.18f, 0.f), 18, 4.0f, 0.75f, 0.75f, -1.2f, false, true, 1.2f);
  }
  if (profile.alert_clip == nullptr)
    return;
  alert_time = animator->get_animation(profile.alert_clip)->get_length();
  play(profile.alert_clip, BLEND_ACTION);
  animator->set_speed_scale(1.f);
}

// Once, the first time it can act below the fury line: a roar, the ribs lit up and the fury pace.
void MeleeEnemy::enrage()
{
  enraged = true;
  alert_time = animator->get_animation(profile.fury_clip)->get_length();
  play(profile.fury_clip, BLEND_ACTION);
  animator->set_speed_scale(1.f);
  if (profile.boss)
  {
    update_boss_hud(true);
    MusicManager::set_boss_intensity(this, 1.05f, 1.4f);
    MusicManager::play_sfx(this, "res://audio/sfx/guino_roar.ogg", 0.f, 0.88f, 0.94f);
    const Vector3 here = get_global_position();
    VfxHelper::spawn_spectral_pillar(this, here, Color(1.f, 0.56f, 0.16f, 0.96f), Color(0.95f, 0.16f, 0.05f, 0.88f), 2.05f, 7.6f, 1.35f, true);
    VfxHelper::spawn_sonic_rings(this, here, Color(1.f, 0.34f, 0.10f, 0.92f), 7.4f, 3, 0.72f);
    VfxHelper::spawn_ground_slam(this, here, Color(1.f, 0.32f, 0.08f, 0.94f), Color(0.42f, 0.28f, 0.22f, 0.75f), 5.6f, 0.55f);
    if (fury_aura != nullptr)
      fury_aura->set_emitting(true);
  }
  if (core.is_valid())
  {
    core->set_feature(BaseMaterial3D::FEATURE_EMISSION, true);
    core->set_emission(CORE_GLOW);
    core->set_emission_energy_multiplier(CORE_ENERGY);
  }
}

void MeleeEnemy::animate_boss_entrance()
{
  if (boss_name_label != nullptr)
  {
    boss_name_label->set_scale(Vector2(1.18f, 1.18f));
    Ref<Tween> nt = create_tween();
    nt->tween_property(boss_name_label, NodePath("scale"), Vector2(1.f, 1.f), 0.52)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_OUT);
  }
}

void MeleeEnemy::update_boss_hud(bool animate)
{
  if (!profile.boss)
    return;

  const Color bar_color = enraged ? Color(0.98f, 0.16f, 0.06f) : Color(0.80f, 0.24f, 0.08f);
  const Color rule_color = enraged ? Color(1.f, 0.30f, 0.10f, 0.98f) : Color(0.92f, 0.48f, 0.18f, 0.94f);
  const Color name_color = enraged ? Color(1.f, 0.84f, 0.62f) : Color(1.f, 0.92f, 0.78f);
  const Color epithet_color = enraged ? Color(1.f, 0.38f, 0.14f, 0.98f) : Color(0.96f, 0.58f, 0.24f, 0.96f);
  const Color phase_color = enraged ? Color(1.f, 0.38f, 0.14f) : Color(0.95f, 0.84f, 0.68f);

  const String epithet_text = enraged
    ? String::utf8("BESTIA DE LA AVENIDA  ·  COSTILLAS EN LLAMAS")
    : String::utf8("BESTIA DE LA AVENIDA  ·  GUARDIÁN DE LA CATEDRAL");
  const String phase_text = enraged
    ? String::utf8("▲  FURIA  ·  LA BESTIA DESATADA  ▲")
    : String::utf8("▲  FASE I  ·  EL ACECHO DE LA GUARIDA  ▲");

  if (boss_bar != nullptr)
    boss_bar->set_fill_color(bar_color);
  if (boss_crest_rule != nullptr)
    boss_crest_rule->set_color(rule_color);
  if (boss_name_label != nullptr)
  {
    boss_name_label->add_theme_color_override("font_color", name_color);
    if (animate)
    {
      boss_name_label->set_scale(Vector2(1.24f, 1.24f));
      Ref<Tween> nt = create_tween();
      nt->tween_property(boss_name_label, NodePath("scale"), Vector2(1.f, 1.f), 0.5)
        ->set_trans(Tween::TRANS_BACK)
        ->set_ease(Tween::EASE_OUT);
    }
  }
  if (boss_epithet_label != nullptr)
  {
    boss_epithet_label->set_text(epithet_text);
    boss_epithet_label->add_theme_color_override("font_color", epithet_color);
  }
  if (boss_phase_label != nullptr)
  {
    boss_phase_label->set_text(phase_text);
    boss_phase_label->add_theme_color_override("font_color", phase_color);
    if (animate)
    {
      boss_phase_label->set_scale(Vector2(1.42f, 1.42f));
      boss_phase_label->set_modulate(Color(1.5f, 1.15f, 0.95f, 1.f));
      Ref<Tween> pt = create_tween()->set_parallel(true);
      pt->tween_property(boss_phase_label, NodePath("scale"), Vector2(1.f, 1.f), 0.55)
        ->set_trans(Tween::TRANS_BACK)
        ->set_ease(Tween::EASE_OUT);
      pt->tween_property(boss_phase_label, NodePath("modulate"), Color(1.f, 1.f, 1.f, 1.f), 0.65);
    }
  }
}

// A beaten boss stays beaten: the inflation it froze is what remembers it.
bool MeleeEnemy::beaten() const
{
  return profile.boss && player != nullptr && player->progress().inflation_frozen(profile.zone);
}

bool MeleeEnemy::sees_player() const
{
  const Vector3 from = aim_point();
  const Vector3 to = player->get_global_position() + PLAYER_CHEST;
  return get_world_3d()->get_direct_space_state()->intersect_ray(PhysicsRayQueryParameters3D::create(from, to, LEVEL_MASK)).is_empty();
}

void MeleeEnemy::start_attack(const Decision & decision)
{
  const EnemyAction action = static_cast<EnemyAction>(decision.attack_id);
  actions.start(action);
  player->attack_turns().take();
  has_turn = true;
  if (action == profile.charge)
    charge_wait = CHARGE_WAIT;

  struck_window = -1;
  motion_animation = animator->get_animation(attack_clip(action));
  motion_track = motion_animation->find_track(root_path, Animation::TYPE_POSITION_3D);
  aim_step();
  current_clip = StringName(); // Always replay even if the same attack repeats back-to-back.
  play(attack_clip(action), BLEND_ACTION);
  animator->set_speed_scale(1.f);

  if (profile.boss && (action == EnemyAction::Crash || action == EnemyAction::Quake))
  {
    const Vector3 fwd = MODEL_FORWARD.rotated(UP, facing_yaw);
    const Color warn_col = enraged ? Color(1.f, 0.26f, 0.08f, 0.72f) : Color(1.f, 0.56f, 0.18f, 0.65f);
    VfxHelper::spawn_ground_telegraph(this, get_global_position() + fwd * 2.0f, warn_col, enraged ? 3.8f : 3.2f, 0.55f);
  }
}

void MeleeEnemy::end_attack()
{
  if (has_turn && player != nullptr)
    player->attack_turns().give_back();
  has_turn = false;
}

// Keeps the blow aimed while it can still turn, and bends its step to end by the player.
void MeleeEnemy::aim_step()
{
  to_player = player->get_global_position() - get_global_position();
  const float length = to_player.slide(UP).length();
  const float clip_step = motion_animation->position_track_interpolate(motion_track, motion_animation->get_length()).length();
  step_scale = PlayerActions::step_scale(length - profile.strike_reach, clip_step);
}

void MeleeEnemy::hit_player()
{
  // One hit per blow, whichever hitbox lands it. Asked on each tick, as with the player's weapon:
  // see PlayerController::hit_targets.
  const int window = actions.window();
  if (window == struck_window)
    return;
  const int strikes = strikes_with(actions.current());
  for (int i = 0; i < HITBOX_COUNT; ++i)
  {
    ShapeCast3D * hitbox = hitboxes[i];
    if ((strikes & (1 << i)) == 0 || hitbox == nullptr)
      continue;
    hitbox->force_shapecast_update();
    for (int k = 0; k < hitbox->get_collision_count(); ++k)
      if (Object::cast_to<PlayerController>(hitbox->get_collider(k)) != nullptr)
      {
        player->take_hit(EnemyActions::timing(actions.current()).damage, get_global_position());
        struck_window = window;
        return;
      }
  }
}

void MeleeEnemy::take_hit(int damage, const Vector3 & attacker, const Vector3 & point)
{
  if (health.dead())
    return;

  const Vector3 away = (get_global_position() - attacker).slide(UP).normalized();
  receive_damage(damage, away, point);

  // Being hit gives the attacker away, wherever it came from.
  if (profile.boss && !fighting)
  {
    begin_boss_tracking();
    MusicManager::start_boss(this, "res://audio/music/boss_guino.ogg", -6.5f, 0.7f);
    update_boss_hud(false);
    animate_boss_entrance();
  }
  context.aware = true;
  wandering = false;
  fighting = true;
  lost_time = 0.f;
  last_seen = attacker;
  to_player = attacker - get_global_position();

  if (health.dead())
  {
    fall();
    return;
  }

  if (!profile.boss && actions.hurt())
  {
    end_attack();
    alert_time = 0.f;
    set_velocity(away * HURT_PUSH);
    attack_wait = WAIT_MIN; // Room to punish, or it would answer every stagger with a blow.
    think_time = UtilityFunctions::randf_range(REACTION_MIN, REACTION_MAX);
    animator->set_speed_scale(1.f);
    current_clip = StringName();
    play(hurt_clip, BLEND_ACTION);
  }
}

void MeleeEnemy::fall()
{
  fighting = false;
  death_timer = 0.f;
  if (profile.boss)
  {
    if (fury_aura != nullptr)
      fury_aura->set_emitting(false);
    player->freeze_inflation(profile.zone);
    MusicManager::end_boss(this, true, 1.8f);
    MusicManager::play_sfx(this, "res://audio/sfx/guino_roar.ogg", -2.5f, 0.72f, 0.78f);
    const Vector3 here = get_global_position();
    VfxHelper::spawn_spectral_pillar(this, here, Color(1.f, 0.68f, 0.24f, 0.94f), Color(0.92f, 0.24f, 0.08f, 0.82f), 2.1f, 8.2f, 1.55f, true);
    VfxHelper::spawn_ground_slam(this, here, Color(1.f, 0.52f, 0.18f, 0.90f), Color(0.42f, 0.34f, 0.28f, 0.78f), 6.6f, 0.72f);
    VfxHelper::spawn_boss_dust_dissolve(
      this,
      model,
      Color(0.46f, 0.40f, 0.36f, 0.86f),
      Color(1.f, 0.48f, 0.14f, 0.94f),
      2.3f,
      1.35f,
      2.0f,
      0.80f,
      2.40f);
  }
  else
  {
    MusicManager::play_sfx(this, "res://audio/sfx/enemy_death.ogg", -6.f, 0.9f, 1.1f);
    VfxHelper::spawn_sprite_burst(this, get_global_position() + Vector3(0.f, 0.85f, 0.f), VfxHelper::SpriteKind::SmokePuff, Color(0.50f, 0.46f, 0.42f, 0.72f), Color(0.16f, 0.15f, 0.15f, 0.f), 16, 2.8f, 0.62f, 0.78f, 0.4f, false);
  }
  end_attack();
  actions.die();
  statuses.clear();
  pay_the_player();
  remove_from_group("targets");
  set_collision_layer(0);
  set_collision_mask(LEVEL_MASK);
  set_velocity(Vector3());
  animator->set_speed_scale(1.f);
  play(death_clip, BLEND_ACTION);
}

// Fire keeps cutting without a blow: no stagger, and it does not give the player away.
void MeleeEnemy::burn(int damage)
{
  if (health.dead())
    return;
  receive_damage(damage, Vector3(), aim_point(), true);
  if (health.dead())
    fall();
}

void MeleeEnemy::pay_the_player()
{
  N58::safe_call("MeleeEnemy::pay_the_player", [&]() {
    player->earn(profile.reward);
    player->unlock_bestiary(profile.model);
    if (profile.boss)
    {
      const float fight_sec = MAX(boss_fight_time, 1.f);
      const int fight_dmg = MAX(0, player->combat_profile_data().damage_taken - boss_start_damage);
      BossRecordsFile::record_victory(
        "Güino",
        player->progress().player_name().c_str(),
        fight_sec,
        fight_dmg,
        boss_fight_deaths);
      const int gained = player->progress().bounty(profile.reward);
      player->show_tutorial_toast(vformat(String::utf8("¡Güino derrotado! +%d lochas · Inflación frenada en la Avenida"), gained));
    }

    const Ref<PackedScene> scene = ResourceLoader::get_singleton()->load("res://scenes/world/loot_pickup.tscn");
    const LootTable & table = profile.loot();
    if (table.total_weight() > 0)
    {
      const ItemId item = table.pick(UtilityFunctions::randi() % table.total_weight());
      if (item != NO_ITEM)
      {
        LootPickup * pickup = Object::cast_to<LootPickup>(scene->instantiate());
        pickup->set_item_key(ItemCatalog::instance()[item].key);
        get_parent()->add_child(pickup);
        pickup->set_global_position(get_global_position());
      }
    }

    // Güino also leaves a permanent +1 coffee charge (or holy water if already at max coffee) to prepare for El Llano.
    if (profile.boss)
    {
      const ItemId bonus = player->progress().coffee_capacity() < PlayerProgress::MAX_COFFEE
        ? ItemCatalog::COFFEE
        : ItemCatalog::HOLY_WATER;
      LootPickup * bonus_pickup = Object::cast_to<LootPickup>(scene->instantiate());
      bonus_pickup->set_item_key(ItemCatalog::instance()[bonus].key);
      get_parent()->add_child(bonus_pickup);
      bonus_pickup->set_global_position(get_global_position() + Vector3(0.9f, 0.f, 0.f));
    }
  });
}

void MeleeEnemy::go_down(float delta)
{
  // Regular enemies stay where they fell until rest/death; bosses ascend into dust and vanish.
  vertical_speed = is_on_floor() ? 0.f : vertical_speed - GRAVITY * delta;
  set_velocity(Vector3(0, vertical_speed, 0));
  move_and_slide();
  if (profile.boss)
  {
    death_timer += delta;
    if (death_timer >= 3.6f)
      queue_free();
  }
}

// The souls rule: dying or resting puts the whole street back, so the player never respawns
// surrounded. It is also the only way the fallen get up, which keeps kills from paying twice.
void MeleeEnemy::reset()
{
  if (beaten())
  {
    queue_free();
    return;
  }
  player_respawns = player->respawn_count();
  end_attack();
  health.restore();
  statuses.clear();
  actions.revive();
  add_to_group("targets");
  set_collision_layer(BODY_LAYERS);
  set_collision_mask(BODY_MASK);
  context.aware = false;
  lost_time = 0.f;
  intent = BehaviorAction::Watch;
  wandering = false;
  wander_time = UtilityFunctions::randf_range(0.f, WANDER_PAUSE_MAX);
  alert_time = 0.f;
  fighting = false;
  enraged = false;
  if (profile.boss)
  {
    if (boss_fight_active && player != nullptr && player->progress().deaths() > boss_start_deaths)
      boss_fight_deaths += (player->progress().deaths() - boss_start_deaths);
    boss_fight_active = false;
    boss_fight_time = 0.f;
    if (fury_aura != nullptr)
      fury_aura->set_emitting(false);
    update_boss_hud(false);
    MusicManager::end_boss(this, true, 1.2f);
  }
  if (core.is_valid())
    core->set_feature(BaseMaterial3D::FEATURE_EMISSION, false);
  attack_wait = WAIT_MAX;
  current_clip = StringName();
  charge_wait = 0.f;
  set_global_position(spawn_point);
  set_velocity(Vector3());
  last_seen = spawn_point;
  facing_yaw = spawn_yaw;
  model->set_rotation(Vector3(0, facing_yaw, 0));
  animator->set_speed_scale(1.f);
  play(idle_clip, 0.f);
}

Vector3 MeleeEnemy::root_motion_step(float delta) const
{
  // Read from the curve on each tick, for the reason given in PlayerController::root_motion_step.
  const float now = actions.elapsed();
  return motion_animation->position_track_interpolate(motion_track, now + delta) -
         motion_animation->position_track_interpolate(motion_track, now);
}

Vector3 MeleeEnemy::path_direction()
{
  const Vector3 here = get_global_position();
  Vector3 step = (navigator->get_next_path_position() - here).slide(UP);
  // At the end of the path, or on a scene with no mesh, the agent has nowhere to send it.
  if (step.length_squared() < MIN_PATH_STEP_SQUARED)
    step = (navigator->get_target_position() - here).slide(UP);
  return step.normalized();
}

Vector3 MeleeEnemy::walk_velocity()
{
  Vector3 toward = to_player.slide(UP);
  const float length = toward.length();
  if (length < 0.01f)
    return Vector3();
  toward /= length;

  switch (intent)
  {
    case BehaviorAction::Watch:
      return wandering ? path_direction() * profile.walk_speed : Vector3();
    case BehaviorAction::Approach:
      return path_direction() * (length > profile.run_from ? profile.run_speed : profile.walk_speed);
    case BehaviorAction::Investigate:
    {
      const float left = (last_seen - get_global_position()).slide(UP).length();
      if (left * left <= ARRIVE_SQUARED)
        return Vector3();
      return path_direction() * (left > profile.run_from ? profile.run_speed : profile.walk_speed);
    }
    case BehaviorAction::Circle:
    {
      // Around the player on its own ring, stepping in or out of it as the player moves.
      const Vector3 around = toward.cross(UP) * circle_side;
      const float in_out = CLAMP((length - circle_gap) * CIRCLE_IN_OUT, -1.f, 1.f);
      return (around + toward * in_out).normalized() * profile.circle_speed;
    }
    default:
      return Vector3();
  }
}

void MeleeEnemy::turn(float delta)
{
  if (actions.attacking() && !actions.tracking())
    return;
  if (actions.current() == EnemyAction::Hurt)
    return;

  // Walking around a car it looks where it goes; attacking, circling, alerting or reacting keep eyes on the player.
  const bool alerting = alert_time > 0.f;
  const bool facing_player = actions.attacking() || intent == BehaviorAction::Circle ||
                             alerting || (context.aware && intent == BehaviorAction::Watch);
  const Vector3 live_to_player = player->get_global_position() - get_global_position();
  Vector3 facing = facing_player ? live_to_player : get_velocity();
  if (!facing_player && context.aware && facing.slide(UP).is_zero_approx())
    facing = live_to_player;
  if ((!context.aware && intent == BehaviorAction::Watch && !wandering && !alerting) || facing.slide(UP).is_zero_approx())
    return;

  const float wanted = Math::atan2(facing.x, facing.z);
  const float rate = actions.attacking() ? TRACK_RATE : TURN_RATE;
  facing_yaw = Math::lerp_angle(facing_yaw, wanted, damp(rate, delta));
  model->set_rotation(Vector3(0, facing_yaw, 0));
}

void MeleeEnemy::play_locomotion(const Vector3 & velocity)
{
  if (intent == BehaviorAction::Circle && circle_time <= 0.f)
  {
    circle_time = UtilityFunctions::randf_range(CIRCLE_SWITCH_MIN, CIRCLE_SWITCH_MAX);
    circle_side = -circle_side;
  }

  const float speed = velocity.length();
  if (speed < MIN_STRIDE)
  {
    play(idle_clip, BLEND_MOVE);
    animator->set_speed_scale(1.f);
    return;
  }

  const auto is_stride_clip = [&](const StringName & clip) {
    return clip == walk_clip || clip == run_clip || clip == walk_back_clip ||
           clip == strafe_left_clip || clip == strafe_right_clip;
  };
  const auto play_stride = [&](const StringName & clip, float ref_speed) {
    const bool keep_phase = is_stride_clip(current_clip) && is_stride_clip(clip) && clip != current_clip;
    const double cur_len = keep_phase ? animator->get_current_animation_length() : 0.0;
    const double phase = (keep_phase && cur_len > 0.001) ? animator->get_current_animation_position() / cur_len : 0.0;
    play(clip, BLEND_MOVE);
    if (keep_phase && animator->get_current_animation_length() > 0.001)
      animator->seek(phase * animator->get_current_animation_length());
    animator->set_speed_scale(CLAMP(speed / MAX(ref_speed, 0.1f), MIN_STRIDE_SCALE, MAX_STRIDE_SCALE));
  };

  if (intent != BehaviorAction::Circle)
  {
    const bool running = speed > (profile.walk_speed + profile.run_speed) * 0.5f;
    play_stride(running ? run_clip : walk_clip, running ? profile.run_speed : profile.walk_speed);
    return;
  }

  // ponytail: the main one of four directions, as PlayerController::strafe_clip_for does.
  const Vector3 local = velocity.rotated(UP, -facing_yaw);
  const bool back = local.z < 0.f && Math::abs(local.z) >= Math::abs(local.x);
  if (Math::abs(local.z) >= Math::abs(local.x))
    play_stride(back ? walk_back_clip : walk_clip, back ? profile.back_speed : profile.circle_speed);
  else
    play_stride(local.x > 0.f ? strafe_left_clip : strafe_right_clip, profile.circle_speed);
}

void MeleeEnemy::play(const StringName & clip, float blend)
{
  if (clip != current_clip)
  {
    animator->play(clip, blend);
    animator->seek(0.0); // Ensures replaying the same clip (hurt/repeat attack) restarts from frame 0.
    current_clip = clip;
  }
}
