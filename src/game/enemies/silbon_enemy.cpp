#include "silbon_enemy.hpp"
#include "bone_projectile.hpp"
#include "entity_distance.hpp"
#include <game/common/safe_guard.hpp>
#include <game/player/player_controller.hpp>
#include <game/ui/stat_bar.hpp>
#include <game/ui/ui_palette.hpp>
#include <game/world/boss_records_file.hpp>
#include <game/world/loot_pickup.hpp>
#include <game/world/music_manager.hpp>
#include <game/world/vfx_helper.hpp>

#include <core/player/player_actions.hpp>
#include <core/progression/item_catalog.hpp>

#include <godot_cpp/classes/gradient.hpp>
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
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace
{
const Vector3 UP(0, 1, 0);
const Vector3 MODEL_FORWARD(0, 0, 1);
const Vector3 PLAYER_CHEST(0, 1.2f, 0);

constexpr uint32_t LEVEL_MASK = 1;
constexpr uint32_t BODY_LAYERS = 12;
constexpr uint32_t BODY_MASK = 11;

constexpr int SILBON_MAX_HEALTH = 1100;
constexpr int SILBON_REWARD = 600;
constexpr float SILBON_AIM_HEIGHT = 2.1f;
constexpr Zone SILBON_ZONE = Zone::Plain;

// Match animate_silbon.py speeds exactly so feet never slide.
constexpr float WALK_SPEED = 1.8f;
constexpr float RUN_SPEED = 6.0f;
constexpr float CIRCLE_SPEED = 1.5f;
constexpr float BACK_SPEED = 1.5f;
constexpr float RUN_FROM = 7.5f;
constexpr float STRIKE_REACH = 2.4f;
constexpr float CIRCLE_GAP = 4.2f;
constexpr float CLOSE_RANGE = 4.8f;

constexpr float GRAVITY = 18.f;
constexpr float ACCELERATION = 9.f;
constexpr float DECELERATION = 12.f;
constexpr float TURN_RATE = 5.5f;
constexpr float TRACK_RATE = 3.6f;

constexpr float THINK_TIME = 0.1f;
constexpr float THINK_JITTER = 0.025f;
constexpr float SIGHT_TIME = 0.2f;
constexpr float SIGHT_RANGE_SQUARED = 28.f * 28.f;
constexpr float HEARING_RANGE_SQUARED = 8.f * 8.f;
constexpr float SIGHT_COS = 0.1f;
constexpr float LOST_TIME = 5.f;
constexpr float SEARCH_TIME = 12.f;
constexpr float ARRIVE_SQUARED = 0.8f * 0.8f;
constexpr float MIN_PATH_STEP_SQUARED = 0.1f * 0.1f;

constexpr float CIRCLE_SWITCH_MIN = 1.5f;
constexpr float CIRCLE_SWITCH_MAX = 3.5f;
constexpr float CIRCLE_IN_OUT = 1.4f;

constexpr float BLEND_MOVE = 0.2f;
constexpr float BLEND_ACTION = 0.1f;
constexpr float MIN_STRIDE = 0.15f;
constexpr float MIN_STRIDE_SCALE = 0.55f;
constexpr float MAX_STRIDE_SCALE = 1.6f;

constexpr float EYE_REST_P1 = 2.5f;
constexpr float EYE_REST_P2 = 4.5f;
constexpr float EYE_REST_P3 = 7.0f;
constexpr float EYE_FLARE = 10.f;
const Color EYE_COLOR_P1(0.85f, 0.9f, 1.f);
const Color EYE_COLOR_P2(1.f, 0.58f, 0.2f);
const Color EYE_COLOR_P3(1.f, 0.18f, 0.14f);

const Color BAR_COLOR_P1(0.72f, 0.08f, 0.1f);
const Color BAR_COLOR_P2(0.84f, 0.2f, 0.08f);
const Color BAR_COLOR_P3(0.95f, 0.06f, 0.18f);

constexpr float WHISTLE_PAUSE_P1 = 4.5f;
constexpr float WHISTLE_PAUSE_P2 = 3.2f;
constexpr float WHISTLE_PAUSE_P3 = 2.2f;
constexpr float WHISTLE_TERRITORY = 65.f;
constexpr float WHISTLE_DB_BASE = -1.f;
constexpr float WHISTLE_SCREAM_DUCK_DB = -14.f;
constexpr float ENRAGE_ROAR_TIME = 1.25f; // Frame 38 of enrage clip at 30 fps.

const StringName & silbon_clip_for(EnemyAction action)
{
  static const StringName RAKE("attack_rake");
  static const StringName SLAM("attack_sack_slam");
  static const StringName SWEEP("attack_sack_sweep");
  static const StringName LUNGE("attack_lunge");
  static const StringName THROW("attack_bone_throw");
  static const StringName SCREAM("attack_scream");
  static const StringName FLURRY("attack_flurry");
  static const StringName IDLE("idle");

  switch (action)
  {
    case EnemyAction::SilbonRake: return RAKE;
    case EnemyAction::SackSlam: return SLAM;
    case EnemyAction::SackSweep: return SWEEP;
    case EnemyAction::SilbonLunge: return LUNGE;
    case EnemyAction::BoneThrow: return THROW;
    case EnemyAction::Scream: return SCREAM;
    case EnemyAction::Flurry: return FLURRY;
    default: return IDLE;
  }
}

float damp(float rate, float delta)
{
  return 1.f - Math::exp(-rate * delta);
}
}

void SilbonEnemy::_bind_methods()
{
  ClassDB::bind_method(D_METHOD("get_wait_for_trigger"), &SilbonEnemy::get_wait_for_trigger);
  ClassDB::bind_method(D_METHOD("set_wait_for_trigger", "value"), &SilbonEnemy::set_wait_for_trigger);
  ADD_PROPERTY(PropertyInfo(Variant::BOOL, "wait_for_trigger"), "set_wait_for_trigger", "get_wait_for_trigger");
  ClassDB::bind_method(D_METHOD("trigger_encounter"), &SilbonEnemy::trigger_encounter);
  ClassDB::bind_method(D_METHOD("current_phase"), &SilbonEnemy::current_phase);
  ClassDB::bind_method(D_METHOD("health_ratio"), &SilbonEnemy::health_ratio);
  ClassDB::bind_method(D_METHOD("take_hit", "damage", "attacker", "point"), &SilbonEnemy::take_hit);
  ADD_SIGNAL(MethodInfo("defeated"));
}

SilbonEnemy::SilbonEnemy()
{
  health = Health(SILBON_MAX_HEALTH);
  aim_height = SILBON_AIM_HEIGHT;
  pinned_bar = true;
}

void SilbonEnemy::_ready()
{
  ready_target();
  player = Object::cast_to<PlayerController>(get_tree()->get_first_node_in_group("player"));
  model = get_node<Node3D>("Model");
  animator = get_node<AnimationPlayer>("Model/AnimationPlayer");

  const String skeleton = "Model/armature_silbon/Skeleton3D/";
  claw_bone = Object::cast_to<Node3D>(get_node_or_null(NodePath(skeleton + String("ClawBone"))));
  claw_hitbox = Object::cast_to<ShapeCast3D>(get_node_or_null(NodePath(skeleton + String("ClawBone/Hitbox"))));
  sack_hitbox = Object::cast_to<ShapeCast3D>(get_node_or_null(NodePath(skeleton + String("SackBone/Hitbox"))));
  slam_hitbox = Object::cast_to<ShapeCast3D>(get_node_or_null(NodePath(skeleton + String("Slam"))));
  scream_hitbox = Object::cast_to<ShapeCast3D>(get_node_or_null(NodePath(skeleton + String("Scream"))));
  slam_dust = Object::cast_to<CPUParticles3D>(get_node_or_null(NodePath(skeleton + String("Slam/Dust"))));
  scream_wave = Object::cast_to<CPUParticles3D>(get_node_or_null(NodePath(skeleton + String("Scream/Wave"))));

  whistle_sound = Object::cast_to<AudioStreamPlayer>(get_node_or_null("Whistle"));
  claw_sound = Object::cast_to<AudioStreamPlayer>(get_node_or_null("ClawSound"));
  sack_sound = Object::cast_to<AudioStreamPlayer>(get_node_or_null("SackSound"));
  throw_sound = Object::cast_to<AudioStreamPlayer>(get_node_or_null("ThrowSound"));
  scream_sound = Object::cast_to<AudioStreamPlayer>(get_node_or_null("ScreamSound"));
  navigator = get_node<NavigationAgent3D>("Navigator");

  boss_bar = Object::cast_to<StatBar>(get_node_or_null("BarLayer/HealthBar"));
  name_label = Object::cast_to<Label>(get_node_or_null("BarLayer/HealthBar/Name"));
  epithet_label = Object::cast_to<Label>(get_node_or_null("BarLayer/HealthBar/Epithet"));
  phase_label = Object::cast_to<Label>(get_node_or_null("BarLayer/HealthBar/PhaseLabel"));
  crest_rule = Object::cast_to<Polygon2D>(get_node_or_null("BarLayer/HealthBar/CrestRule"));

  spawn_point = last_seen = get_global_position();
  facing_yaw = spawn_yaw = get_rotation().y;
  set_rotation(Vector3());
  model->set_rotation(Vector3(0, facing_yaw, 0));

  root_path = NodePath("armature_silbon/Skeleton3D:root");
  animator->set_root_motion_track(root_path);

  MeshInstance3D * body = Object::cast_to<MeshInstance3D>(get_node_or_null(NodePath(skeleton + String("silbon"))));
  if (body != nullptr)
  {
    const Ref<Mesh> mesh = body->get_mesh();
    for (int surface = 0; surface < mesh->get_surface_count(); ++surface)
    {
      const Ref<StandardMaterial3D> material = mesh->surface_get_material(surface);
      if (material.is_valid() && material->get_name() == "eye_glow")
      {
        eyes = material->duplicate();
        body->set_surface_override_material(surface, eyes);
        break;
      }
    }
  }

  think_time = UtilityFunctions::randf_range(0.f, THINK_TIME);
  sight_time = UtilityFunctions::randf_range(0.f, SIGHT_TIME);
  circle_side = UtilityFunctions::randf() < 0.5f ? -1.f : 1.f;
  whistle_cooldown = 1.5f;

  // Persistent spectral phase mist & escalating wrath sparks orbiting El Silbón.
  phase_aura = VfxHelper::create_sprite_particles(
    VfxHelper::SpriteKind::SmokeWisp,
    Color(0.68f, 0.84f, 1.f, 0.34f),
    Color(0.18f, 0.28f, 0.48f, 0.f),
    26,
    0.78f,
    1.45f,
    1.05f,
    0.55f,
    true,
    0.72f);
  phase_aura->set_position(Vector3(0.f, 1.15f, 0.f));
  add_child(phase_aura);

  phase_sparks = VfxHelper::create_sprite_particles(
    VfxHelper::SpriteKind::SparkBolt,
    Color(1.f, 0.58f, 0.22f, 0.88f),
    Color(0.85f, 0.14f, 0.18f, 0.f),
    18,
    0.52f,
    0.65f,
    2.4f,
    1.1f,
    true,
    0.85f);
  phase_sparks->set_position(Vector3(0.f, 1.45f, 0.f));
  phase_sparks->set_emitting(false);
  add_child(phase_sparks);

  update_phase_hud(false);
  sync_adaptive_profile();
  play(idle_clip, 0.f);
  if (beaten())
    queue_free();
}

void SilbonEnemy::sync_adaptive_profile()
{
  if (player == nullptr)
    return;
  ai.apply_profile(player->combat_profile_data());
}

void SilbonEnemy::_exit_tree()
{
  end_attack();
}

void SilbonEnemy::_process(double delta)
{
  const float dt = static_cast<float>(delta);
  hud_clock += dt;
  update_health_bar(dt);
  if (eyes.is_valid() && !health.dead())
  {
    if (eye_override)
    {
      eyes->set_emission_energy_multiplier(eye_override_energy);
    }
    else
    {
      float rest = EYE_REST_P1;
      if (ai.phase() == SilbonPhase::Phase2)
        rest = EYE_REST_P2;
      else if (ai.phase() == SilbonPhase::Phase3)
        rest = EYE_REST_P3;
      const bool flare = actions.winding_up() || actions.current() == EnemyAction::Enrage || actions.current() == EnemyAction::Scream;
      eyes->set_emission_energy_multiplier(flare ? EYE_FLARE : rest);
    }
  }
  if (fighting && !health.dead() && name_label != nullptr && ai.phase() == SilbonPhase::Phase3)
  {
    const float pulse = 0.5f + 0.5f * Math::sin(hud_clock * 5.2f);
    name_label->add_theme_color_override("font_color", Color(1.f, 0.88f - pulse * 0.22f, 0.72f - pulse * 0.24f, 1.f));
  }
}

void SilbonEnemy::_physics_process(double delta_time)
{
  const float real_delta = static_cast<float>(delta_time);
  if (player == nullptr)
    return;
  if (player_respawns != player->respawn_count())
    reset();

  const int burned = statuses.update(real_delta);
  if (burned > 0)
    burn(burned);

  const float haste = SilbonAI::haste_for(ai.phase());
  const float slow = statuses.slow_scale() * haste;
  const float delta = real_delta * slow;
  animator->set_speed_scale(animator->get_speed_scale() / applied_slow);

  const EnemyAction before = actions.current();
  if (actions.update(delta))
  {
    if (before < EnemyAction::None)
    {
      end_attack();
      attack_wait = UtilityFunctions::randf_range(SilbonAI::wait_min_for(ai.phase()), SilbonAI::wait_max_for(ai.phase()));
    }
    else if (before == EnemyAction::Enrage)
      attack_wait = 0.25f;
  }

  ai.update(delta);
  attack_wait = MAX(attack_wait - delta, 0.f);
  circle_time -= delta;
  if (fighting && !health.dead())
  {
    if (!cinematic_pose_active)
      boss_fight_time += real_delta;
    adapt_sync_timer += real_delta;
    if (adapt_sync_timer >= 4.f)
    {
      adapt_sync_timer = 0.f;
      sync_adaptive_profile();
    }
  }

  if (actions.current() == EnemyAction::Dead)
  {
    applied_slow = 1.f;
    go_down(real_delta);
    return;
  }

  update_whistle(real_delta);

  // Mid-enrage roar SFX + monumental spectral pillar + sonic howl waves when he rises to full height.
  if (actions.current() == EnemyAction::Enrage && !enrage_roared && actions.elapsed() >= ENRAGE_ROAR_TIME)
  {
    enrage_roared = true;
    MusicManager::play_sfx(this, "res://audio/sfx/silbon_enrage.ogg", -1.f, 0.96f, 1.04f);
    if (scream_sound != nullptr)
      scream_sound->play();
    if (scream_wave != nullptr)
      scream_wave->restart();
    const bool p3 = ai.phase() == SilbonPhase::Phase3;
    const Color core_col = p3 ? Color(1.f, 0.24f, 0.34f, 0.96f) : Color(1.f, 0.66f, 0.26f, 0.94f);
    const Color outer_col = p3 ? Color(0.68f, 0.08f, 0.28f, 0.84f) : Color(0.95f, 0.36f, 0.10f, 0.80f);
    const Vector3 here = get_global_position();
    VfxHelper::spawn_spectral_pillar(this, here, core_col, outer_col, p3 ? 2.15f : 1.75f, p3 ? 8.6f : 7.0f, 1.35f, p3);
    VfxHelper::spawn_sonic_rings(this, here, core_col, p3 ? 8.8f : 7.0f, 4, 0.78f);
    VfxHelper::spawn_ground_slam(this, here, core_col, Color(0.32f, 0.28f, 0.36f, 0.72f), p3 ? 6.0f : 4.6f, 0.58f);
  }

  if (cinematic_pose_active)
  {
    applied_slow = 1.f;
    vertical_speed = is_on_floor() ? 0.f : vertical_speed - GRAVITY * real_delta;
    set_velocity(Vector3(0.f, vertical_speed, 0.f));
    move_and_slide();
    return;
  }

  think_time -= delta;
  sight_time -= delta;
  if (!actions.busy() && think_time <= 0.f)
    think();

  Vector3 velocity = get_velocity();
  velocity.y = 0.f;
  if (actions.attacking())
  {
    if (actions.tracking())
      aim_step();
    handle_attack_windows(delta);
    if (motion_track >= 0 && motion_animation.is_valid())
      velocity = root_motion_step(delta).rotated(UP, facing_yaw) * step_scale / real_delta;
    else
      velocity = velocity.move_toward(Vector3(), DECELERATION * delta);
  }
  else if (actions.busy())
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

  applied_slow = slow;
  animator->set_speed_scale(animator->get_speed_scale() * slow);
}

void SilbonEnemy::think()
{
  think_time = THINK_TIME + UtilityFunctions::randf_range(-THINK_JITTER, THINK_JITTER);
  sense();
  if (actions.busy())
    return;

  if (!aware)
  {
    intent = MoveIntent::Watch;
    return;
  }

  // Trigger phase transitions (66% -> Phase 2, 33% -> Phase 3) with enrage animation + HUD feedback.
  if (ai.check_phase_transition(health.ratio()))
  {
    start_enrage();
    return;
  }

  if (!sees_target)
  {
    intent = MoveIntent::Investigate;
    navigator->set_target_position(last_seen);
    return;
  }

  const bool can_attack = attack_wait <= 0.f && (has_turn || player->attack_turns().available());
  if (can_attack)
  {
    // J-017: rank all eligible attacks in DeSiGNAR FixedHeap and extract candidates in O(lg k)
    // until one satisfies facing and line-of-sight constraints (e.g., Scream punishes flanking
    // when forward attacks are rejected, or close moves replace a blocked BoneThrow).
    const Vector3 flat = to_player.slide(UP);
    const bool facing_player = flat.length_squared() < 0.01f ||
                               flat.normalized().dot(MODEL_FORWARD.rotated(UP, facing_yaw)) >= 0.55f;
    const bool clear_sight = sees_player();

    ai.prepare_candidates(distance);
    EnemyAction picked = EnemyAction::None;
    bool had_unaimed = false;
    while (ai.has_candidate())
    {
      const EnemyAction candidate = ai.pop_next_attack();
      const bool needs_aim = candidate != EnemyAction::Scream;
      const bool needs_los = candidate == EnemyAction::BoneThrow || candidate == EnemyAction::SilbonLunge;
      if (needs_los && !clear_sight)
        continue;
      if (needs_aim && !facing_player)
      {
        had_unaimed = true;
        continue;
      }
      picked = candidate;
      break;
    }

    if (picked != EnemyAction::None)
    {
      intent = MoveIntent::Circle;
      ai.commit_attack(picked);
      if (player != nullptr)
      {
        player->combat_profile_data().record_silbon_attack(picked);
        player->mark_combat_profile_dirty();
      }
      start_attack(picked);
      return;
    }
    if (had_unaimed)
    {
      intent = MoveIntent::Watch;
      return;
    }
  }

  if (distance > CLOSE_RANGE)
  {
    intent = MoveIntent::Approach;
    navigator->set_target_position(player->get_global_position());
  }
  else
    intent = MoveIntent::Circle;
}

void SilbonEnemy::sense()
{
  const Vector3 here = get_global_position();
  const Vector3 target = player->get_global_position();
  to_player = target - here;
  const float squared = entity_distance_squared(here, target);
  distance = Math::sqrt(squared);

  if (player->is_dead())
  {
    aware = false;
    fighting = false;
    lost_time = 0.f;
    return;
  }

  if (wait_for_trigger && !triggered)
  {
    aware = false;
    fighting = false;
    return;
  }

  if (sight_time <= 0.f)
  {
    sight_time = SIGHT_TIME;
    const bool ahead = to_player.slide(UP).normalized().dot(MODEL_FORWARD.rotated(UP, facing_yaw)) > SIGHT_COS;
    const bool can_notice = aware || squared < HEARING_RANGE_SQUARED || ahead;
    const bool seen = squared < SIGHT_RANGE_SQUARED && can_notice && sees_player();
    if (seen && !aware)
      notice();
    aware = aware || seen;
    lost_time = seen ? 0.f : lost_time + SIGHT_TIME;
    if (seen)
      last_seen = target;
  }

  sees_target = lost_time < LOST_TIME;
  if (lost_time > SEARCH_TIME)
  {
    aware = false;
    last_seen = spawn_point;
  }
  fighting = aware;
}

void SilbonEnemy::trigger_encounter()
{
  if (health.dead() || triggered || player == nullptr || player->is_dead())
    return;

  cinematic_pose_active = false;
  eye_override = false;
  triggered = true;
  const Vector3 here = get_global_position();
  const Vector3 target = player->get_global_position();
  to_player = target - here;
  distance = Math::sqrt(entity_distance_squared(here, target));
  last_seen = target;
  lost_time = 0.f;
  sees_target = true;
  notice();
}

void SilbonEnemy::prepare_cinematic_pose(const Vector3 & look_at_point)
{
  if (health.dead())
    return;
  cinematic_pose_active = true;
  set_velocity(Vector3());
  const Vector3 offset = (look_at_point - get_global_position()).slide(UP);
  if (offset.length_squared() > 0.001f)
  {
    facing_yaw = Math::atan2(offset.x, offset.z);
    if (model != nullptr)
      model->set_rotation(Vector3(0.f, facing_yaw, 0.f));
  }
  if (animator != nullptr)
  {
    animator->set_speed_scale(1.f);
    play(idle_clip, 0.1f);
  }
}

void SilbonEnemy::play_cinematic_clip(const StringName & clip, float blend)
{
  if (health.dead() || animator == nullptr)
    return;
  cinematic_pose_active = true;
  animator->set_speed_scale(1.f);
  current_clip = StringName(); // Force replay even if clip matches previous state.
  play(clip, blend);
}

void SilbonEnemy::set_cinematic_eye_flare(bool active, float energy)
{
  eye_override = active;
  eye_override_energy = energy;
  if (eyes.is_valid() && active)
    eyes->set_emission_energy_multiplier(energy);
}

void SilbonEnemy::begin_boss_tracking()
{
  if (boss_fight_active || player == nullptr)
    return;
  boss_fight_active = true;
  boss_fight_time = 0.f;
  boss_start_damage = player->combat_profile_data().damage_taken;
  boss_start_deaths = player->progress().deaths();
}

void SilbonEnemy::start_battle_from_intro(bool music_already_started, bool skipped)
{
  if (health.dead() || player == nullptr || player->is_dead())
    return;

  cinematic_pose_active = false;
  eye_override = false;
  triggered = true;
  aware = true;
  fighting = true;
  begin_boss_tracking();
  const Vector3 here = get_global_position();
  const Vector3 target = player->get_global_position();
  to_player = target - here;
  distance = Math::sqrt(entity_distance_squared(here, target));
  last_seen = target;
  lost_time = 0.f;
  sees_target = true;
  attack_wait = 0.75f;
  whistle_cooldown = WHISTLE_PAUSE_P1;
  adapt_sync_timer = 0.f;
  sync_adaptive_profile();
  player->flush_combat_profile();

  if (animator != nullptr)
  {
    animator->set_speed_scale(1.f);
    if (skipped)
      play(idle_clip, 0.22f);
  }

  if (!music_already_started)
    MusicManager::start_boss(this, "res://audio/music/boss_silbon.ogg", -6.0f, 0.5f);

  update_phase_hud(false);
  if (name_label != nullptr)
  {
    name_label->set_scale(Vector2(1.18f, 1.18f));
    Ref<Tween> nt = create_tween();
    nt->tween_property(name_label, NodePath("scale"), Vector2(1.f, 1.f), 0.55)
      ->set_trans(Tween::TRANS_CUBIC)
      ->set_ease(Tween::EASE_OUT);
  }
}

void SilbonEnemy::notice()
{
  triggered = true;
  aware = true;
  fighting = true;
  begin_boss_tracking();
  adapt_sync_timer = 0.f;
  sync_adaptive_profile();
  if (player != nullptr)
    player->flush_combat_profile();
  actions.start(EnemyAction::Whistle);
  play(whistle_clip, BLEND_ACTION);
  animator->set_speed_scale(1.f);

  if (whistle_sound != nullptr)
  {
    whistle_sound->set_volume_db(WHISTLE_DB_BASE + SilbonAI::inverted_whistle_db(distance));
    whistle_sound->play();
    whistle_cooldown = WHISTLE_PAUSE_P1;
  }

  MusicManager::start_boss(this, "res://audio/music/boss_silbon.ogg", -6.0f, 0.6f);
  VfxHelper::spawn_sonic_rings(this, get_global_position(), Color(0.75f, 0.88f, 1.f, 0.82f), 5.6f, 2, 0.65f);
  VfxHelper::spawn_sprite_burst(this, get_global_position() + Vector3(0.f, 0.5f, 0.f), VfxHelper::SpriteKind::SmokeWisp, Color(0.76f, 0.88f, 1.f, 0.62f), Color(0.22f, 0.30f, 0.50f, 0.f), 20, 2.8f, 0.72f, 1.0f, 0.8f, true, true, 1.0f);
  VfxHelper::spawn_flash_light(this, get_global_position() + Vector3(0.f, 2.2f, 0.f), Color(0.75f, 0.88f, 1.f), 3.2f, 11.f, 0.38f);
}

void SilbonEnemy::start_enrage()
{
  end_attack();
  enrage_roared = false;
  actions.start(EnemyAction::Enrage);
  play(enrage_clip, BLEND_ACTION);
  animator->set_speed_scale(1.f);
  update_phase_hud(true);
  if (ai.phase() == SilbonPhase::Phase3)
    MusicManager::set_boss_intensity(this, 1.06f, 1.8f);
  else if (ai.phase() == SilbonPhase::Phase2)
    MusicManager::set_boss_intensity(this, 1.03f, 0.9f);
}

void SilbonEnemy::start_attack(EnemyAction action)
{
  actions.start(action);
  player->attack_turns().take();
  has_turn = true;
  struck_window = -1;
  bone_thrown = false;

  const StringName & clip = silbon_clip_for(action);
  motion_animation = animator->get_animation(clip);
  motion_track = motion_animation.is_valid() ? motion_animation->find_track(root_path, Animation::TYPE_POSITION_3D) : -1;
  aim_step();
  current_clip = StringName(); // Always replay even if the same attack repeats back-to-back.
  play(clip, BLEND_ACTION);
  animator->set_speed_scale(1.f);

  // Readable atmospheric windup telegraphs for El Silbón's heaviest signature attacks.
  const Color pcol = phase_vfx_color();
  const Vector3 fwd = MODEL_FORWARD.rotated(UP, facing_yaw);
  if (action == EnemyAction::SackSlam)
  {
    VfxHelper::spawn_ground_telegraph(this, get_global_position() + fwd * 2.1f, Color(pcol.r, pcol.g, pcol.b, 0.65f), 3.1f, 0.58f);
  }
  else if (action == EnemyAction::Scream)
  {
    VfxHelper::spawn_ground_telegraph(this, get_global_position(), Color(pcol.r, pcol.g, pcol.b, 0.72f), 5.6f, 0.56f);
    VfxHelper::spawn_sprite_burst(this, get_global_position() + Vector3(0.f, 1.4f, 0.f), VfxHelper::SpriteKind::SmokeWisp, Color(pcol.r, pcol.g, pcol.b, 0.58f), Color(0.18f, 0.24f, 0.40f, 0.f), 16, 2.2f, 0.62f, 0.55f, 0.6f, true, true, 1.4f);
  }
  else if (action == EnemyAction::Flurry && claw_bone != nullptr)
  {
    VfxHelper::spawn_hit_impact(this, claw_bone->get_global_position(), UP, pcol, 1.25f, ai.phase() != SilbonPhase::Phase1);
  }
}

void SilbonEnemy::end_attack()
{
  if (has_turn && player != nullptr)
    player->attack_turns().give_back();
  has_turn = false;
}

void SilbonEnemy::handle_attack_windows(float delta)
{
  const EnemyAction current = actions.current();
  const int window = actions.window();
  if (window < 0)
    return;

  const int prev_window = EnemyActions::window_at(EnemyActions::timing(current), actions.elapsed() - delta);
  const bool entered = prev_window != window;
  const int damage = EnemyActions::timing(current).damage;
  const Color pcol = phase_vfx_color();
  const Vector3 fwd = MODEL_FORWARD.rotated(UP, facing_yaw);

  switch (current)
  {
    case EnemyAction::SilbonRake:
      if (entered)
      {
        if (claw_sound != nullptr)
          claw_sound->play();
        const Vector3 pos = get_global_position() + Vector3(0.f, 1.55f, 0.f) + fwd * 1.15f;
        VfxHelper::spawn_slash_arc(this, pos, facing_yaw, 0.42f, 1.85f, pcol, VfxHelper::SlashStyle::ClawRake, 0.26f, false);
        VfxHelper::spawn_flash_light(this, pos, pcol, 2.4f, 6.5f, 0.2f);
      }
      hit_player_with(claw_hitbox, window, damage);
      break;

    case EnemyAction::SilbonLunge:
      if (entered)
      {
        if (claw_sound != nullptr)
          claw_sound->play();
        const Vector3 pos = get_global_position() + Vector3(0.f, 1.45f, 0.f) + fwd * 0.95f;
        VfxHelper::spawn_slash_arc(this, pos, facing_yaw, 0.f, 2.35f, pcol, VfxHelper::SlashStyle::LungePierce, 0.30f, false);
        VfxHelper::spawn_sprite_burst(this, pos, VfxHelper::SpriteKind::TraceStreak, pcol, Color(pcol.r * 0.3f, pcol.g * 0.3f, pcol.b * 0.4f, 0.f), 14, 7.5f, 0.48f, 0.35f, 0.f, true);
        VfxHelper::spawn_flash_light(this, pos + fwd * 1.1f, pcol, 2.8f, 7.5f, 0.22f);
      }
      hit_player_with(claw_hitbox, window, damage);
      break;

    case EnemyAction::SackSweep:
      if (entered)
      {
        if (sack_sound != nullptr)
          sack_sound->play();
        const Vector3 pos = get_global_position() + Vector3(0.f, 1.32f, 0.f) + fwd * 0.65f;
        VfxHelper::spawn_slash_arc(this, pos, facing_yaw, 0.12f, 2.65f, pcol.lerp(Color(0.95f, 0.86f, 0.68f, 0.92f), 0.35f), VfxHelper::SlashStyle::SackSweep, 0.30f, false);
        VfxHelper::spawn_sprite_burst(this, pos + fwd * 1.2f, VfxHelper::SpriteKind::SmokePuff, Color(0.62f, 0.58f, 0.52f, 0.55f), Color(0.26f, 0.24f, 0.22f, 0.f), 14, 4.2f, 0.68f, 0.58f, -1.2f, false);
      }
      hit_player_with(sack_hitbox, window, damage);
      break;

    case EnemyAction::SackSlam:
      if (entered)
      {
        if (sack_sound != nullptr)
          sack_sound->play();
        if (slam_dust != nullptr)
          slam_dust->restart();
        const Vector3 slam_pos = slam_hitbox != nullptr ? slam_hitbox->get_global_position() : (get_global_position() + fwd * 1.9f);
        const Vector3 ground_pos(slam_pos.x, get_global_position().y, slam_pos.z);
        VfxHelper::spawn_ground_slam(this, ground_pos, pcol.lerp(Color(0.96f, 0.80f, 0.52f, 0.92f), 0.45f), Color(0.54f, 0.48f, 0.44f, 0.72f), 4.7f, 0.48f);
      }
      hit_player_with(sack_hitbox, window, damage);
      hit_player_with(slam_hitbox, window, damage);
      break;

    case EnemyAction::Flurry:
      if (window < 2)
      {
        if (entered)
        {
          if (claw_sound != nullptr)
            claw_sound->play();
          const bool second = window == 1;
          const Vector3 pos = get_global_position() + Vector3(0.f, 1.55f, 0.f) + fwd * 1.2f;
          VfxHelper::spawn_slash_arc(this, pos, facing_yaw, second ? -0.46f : 0.46f, 2.0f, pcol, VfxHelper::SlashStyle::ClawRake, 0.24f, second);
          VfxHelper::spawn_flash_light(this, pos, pcol, 2.6f, 7.f, 0.18f);
        }
        hit_player_with(claw_hitbox, window, damage);
      }
      else
      {
        if (entered)
        {
          if (sack_sound != nullptr)
            sack_sound->play();
          if (slam_dust != nullptr)
            slam_dust->restart();
          const Vector3 slam_pos = slam_hitbox != nullptr ? slam_hitbox->get_global_position() : (get_global_position() + fwd * 2.0f);
          const Vector3 ground_pos(slam_pos.x, get_global_position().y, slam_pos.z);
          const Color fin_col = Color(1.f, 0.28f, 0.22f, 0.95f);
          VfxHelper::spawn_ground_slam(this, ground_pos, fin_col, Color(0.46f, 0.36f, 0.36f, 0.75f), 5.5f, 0.52f);
          VfxHelper::spawn_sonic_rings(this, ground_pos, fin_col, 6.2f, 2, 0.55f);
        }
        hit_player_with(sack_hitbox, window, damage + 10);
        hit_player_with(slam_hitbox, window, damage + 10);
      }
      break;

    case EnemyAction::Scream:
      if (entered)
      {
        if (scream_sound != nullptr)
          scream_sound->play();
        if (scream_wave != nullptr)
          scream_wave->restart();
        const Vector3 here = get_global_position();
        VfxHelper::spawn_sonic_rings(this, here, pcol, 7.4f, 4, 0.76f);
        VfxHelper::spawn_flash_light(this, here + Vector3(0.f, 2.2f, 0.f), pcol, 4.4f, 13.f, 0.38f);
      }
      hit_player_with(scream_hitbox, window, damage);
      break;

    case EnemyAction::BoneThrow:
      if (!bone_thrown)
      {
        bone_thrown = true;
        if (throw_sound != nullptr)
          throw_sound->play();
        const Vector3 origin = claw_bone != nullptr ? claw_bone->get_global_position() : (get_global_position() + Vector3(0.f, 2.2f, 0.f));
        VfxHelper::spawn_hit_impact(this, origin, fwd, pcol, 1.15f, false);
        launch_bone();
      }
      break;

    default:
      break;
  }
}

void SilbonEnemy::hit_player_with(ShapeCast3D * hitbox, int window, int damage)
{
  if (hitbox == nullptr || window == struck_window)
    return;

  hitbox->force_shapecast_update();
  for (int i = 0; i < hitbox->get_collision_count(); ++i)
  {
    if (Object::cast_to<PlayerController>(hitbox->get_collider(i)) != nullptr)
    {
      player->take_hit(damage, get_global_position());
      struck_window = window;
      return;
    }
  }
}

void SilbonEnemy::launch_bone()
{
  if (player == nullptr || get_parent() == nullptr)
    return;

  const Vector3 origin = claw_bone != nullptr ? claw_bone->get_global_position()
                                              : get_global_position() + Vector3(0.f, 2.2f, 0.f);
  const Vector3 target = player->get_global_position() + PLAYER_CHEST;

  BoneProjectile * bone = memnew(BoneProjectile);
  get_parent()->add_child(bone);
  bone->launch(origin, target, EnemyActions::timing(EnemyAction::BoneThrow).damage);
}

void SilbonEnemy::update_whistle(float real_delta)
{
  if (whistle_sound == nullptr || player == nullptr || player->is_dead())
    return;
  if (wait_for_trigger && !triggered)
    return;

  const float dist = (player->get_global_position() - get_global_position()).slide(UP).length();
  if (!fighting && dist > WHISTLE_TERRITORY)
    return;

  float target_db = WHISTLE_DB_BASE + SilbonAI::inverted_whistle_db(dist);
  if (actions.current() == EnemyAction::Scream || actions.current() == EnemyAction::Enrage)
    target_db += WHISTLE_SCREAM_DUCK_DB;

  whistle_sound->set_volume_db(Math::lerp(whistle_sound->get_volume_db(), target_db, damp(6.f, real_delta)));

  if (!whistle_sound->is_playing())
  {
    whistle_cooldown -= real_delta;
    if (whistle_cooldown <= 0.f && actions.current() != EnemyAction::Scream && actions.current() != EnemyAction::Enrage)
    {
      whistle_sound->set_volume_db(target_db);
      whistle_sound->play();
      if (ai.phase() == SilbonPhase::Phase3)
        whistle_cooldown = WHISTLE_PAUSE_P3;
      else if (ai.phase() == SilbonPhase::Phase2)
        whistle_cooldown = WHISTLE_PAUSE_P2;
      else
        whistle_cooldown = WHISTLE_PAUSE_P1;
    }
  }
}

void SilbonEnemy::update_phase_hud(bool animate)
{
  const SilbonPhase p = ai.phase();
  Color bar_color = BAR_COLOR_P1;
  Color eye_color = EYE_COLOR_P1;
  Color name_color(0.99f, 0.94f, 0.80f);
  Color epithet_color(0.95f, 0.74f, 0.34f, 0.96f);
  Color badge_color(0.92f, 0.86f, 0.72f);
  Color rule_color(0.95f, 0.72f, 0.30f, 0.92f);
  String epithet_text = String::utf8("EL LADRÓN DE LA MÚSICA  ·  LEYENDA DEL LLANO");
  String text = String::utf8("◆  FASE I  ·  EL ACECHO  ◆");

  if (p == SilbonPhase::Phase2)
  {
    bar_color = BAR_COLOR_P2;
    eye_color = EYE_COLOR_P2;
    name_color = Color(1.f, 0.90f, 0.68f);
    epithet_color = Color(1.f, 0.64f, 0.24f, 0.98f);
    badge_color = Color(1.f, 0.74f, 0.3f);
    rule_color = Color(1.f, 0.56f, 0.18f, 0.95f);
    epithet_text = String::utf8("EL LADRÓN DE LA MÚSICA  ·  FURIA DEL LLANO");
    text = String::utf8("◆  FASE II  ·  FURIA DE HUESOS  ◆");
  }
  else if (p == SilbonPhase::Phase3)
  {
    bar_color = BAR_COLOR_P3;
    eye_color = EYE_COLOR_P3;
    name_color = Color(1.f, 0.84f, 0.68f);
    epithet_color = Color(1.f, 0.32f, 0.28f, 0.98f);
    badge_color = Color(1.f, 0.32f, 0.28f);
    rule_color = Color(0.96f, 0.22f, 0.24f, 0.96f);
    epithet_text = String::utf8("EL QUE SILBA EN LA OSCURIDAD  ·  PESADILLA DEL LLANO");
    text = String::utf8("◆  FASE III  ·  EL SILBIDO FINAL  ◆");
  }

  if (boss_bar != nullptr)
    boss_bar->set_fill_color(bar_color);
  if (eyes.is_valid())
    eyes->set_emission(eye_color);
  if (crest_rule != nullptr)
    crest_rule->set_color(rule_color);
  if (name_label != nullptr)
  {
    name_label->add_theme_color_override("font_color", name_color);
    if (animate)
    {
      name_label->set_scale(Vector2(1.22f, 1.22f));
      Ref<Tween> nt = create_tween();
      nt->tween_property(name_label, NodePath("scale"), Vector2(1.f, 1.f), 0.5)
        ->set_trans(Tween::TRANS_BACK)
        ->set_ease(Tween::EASE_OUT);
    }
  }
  if (epithet_label != nullptr)
  {
    epithet_label->set_text(epithet_text);
    epithet_label->add_theme_color_override("font_color", epithet_color);
  }

  if (phase_label != nullptr)
  {
    phase_label->set_text(text);
    phase_label->add_theme_color_override("font_color", badge_color);
    if (animate)
    {
      phase_label->set_scale(Vector2(1.45f, 1.45f));
      phase_label->set_modulate(Color(1.5f, 1.3f, 1.1f, 1.f));
      Ref<Tween> tween = create_tween();
      tween->set_parallel(true);
      tween->tween_property(phase_label, NodePath("scale"), Vector2(1.f, 1.f), 0.55)
        ->set_trans(Tween::TRANS_BACK)
        ->set_ease(Tween::EASE_OUT);
      tween->tween_property(phase_label, NodePath("modulate"), Color(1.f, 1.f, 1.f, 1.f), 0.65);
    }
  }
  update_phase_aura();
}

Color SilbonEnemy::phase_vfx_color() const
{
  if (ai.phase() == SilbonPhase::Phase3)
    return Color(1.f, 0.20f, 0.28f, 0.96f);
  if (ai.phase() == SilbonPhase::Phase2)
    return Color(1.f, 0.56f, 0.20f, 0.94f);
  return Color(0.74f, 0.90f, 1.f, 0.92f);
}

void SilbonEnemy::update_phase_aura()
{
  const SilbonPhase p = ai.phase();
  if (phase_aura != nullptr)
  {
    const Color c0 = p == SilbonPhase::Phase3 ? Color(0.95f, 0.16f, 0.28f, 0.52f)
                   : p == SilbonPhase::Phase2 ? Color(1.f, 0.52f, 0.16f, 0.44f)
                                              : Color(0.68f, 0.84f, 1.f, 0.34f);
    const Color c1 = p == SilbonPhase::Phase3 ? Color(0.32f, 0.04f, 0.18f, 0.f)
                   : p == SilbonPhase::Phase2 ? Color(0.42f, 0.12f, 0.05f, 0.f)
                                              : Color(0.18f, 0.28f, 0.48f, 0.f);
    Ref<Gradient> ramp;
    ramp.instantiate();
    PackedFloat32Array offsets;
    offsets.push_back(0.f);
    offsets.push_back(0.25f);
    offsets.push_back(1.f);
    ramp->set_offsets(offsets);
    PackedColorArray cols;
    cols.push_back(Color(c0.r, c0.g, c0.b, 0.f));
    cols.push_back(c0);
    cols.push_back(c1);
    ramp->set_colors(cols);
    phase_aura->set_color_ramp(ramp);
    phase_aura->set_param_max(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, p == SilbonPhase::Phase3 ? 2.2f : (p == SilbonPhase::Phase2 ? 1.55f : 1.05f));
    phase_aura->set_emitting(!health.dead());
  }
  if (phase_sparks != nullptr)
  {
    const bool show_sparks = !health.dead() && p != SilbonPhase::Phase1;
    phase_sparks->set_emitting(show_sparks);
    if (show_sparks)
    {
      const Color s0 = p == SilbonPhase::Phase3 ? Color(1.f, 0.22f, 0.32f, 0.95f) : Color(1.f, 0.64f, 0.24f, 0.85f);
      const Color s1 = p == SilbonPhase::Phase3 ? Color(0.55f, 0.06f, 0.22f, 0.f) : Color(0.75f, 0.22f, 0.06f, 0.f);
      Ref<Gradient> sramp;
      sramp.instantiate();
      PackedColorArray scols;
      scols.push_back(s0);
      scols.push_back(s1);
      sramp->set_colors(scols);
      phase_sparks->set_color_ramp(sramp);
    }
  }
}

void SilbonEnemy::take_hit(int damage, const Vector3 & attacker, const Vector3 & point)
{
  if (health.dead())
    return;

  const Vector3 away = (get_global_position() - attacker).slide(UP).normalized();
  receive_damage(damage, away, point);

  triggered = true;
  aware = true;
  fighting = true;
  begin_boss_tracking();
  lost_time = 0.f;
  last_seen = attacker;
  to_player = attacker - get_global_position();

  if (health.dead())
  {
    fall();
    return;
  }
}

void SilbonEnemy::fall()
{
  fighting = false;
  player->freeze_inflation(SILBON_ZONE);
  player->freeze_inflation(Zone::Avenue);
  player->flush_combat_profile();
  end_attack();
  actions.die();
  statuses.clear();
  pay_the_player();
  if (whistle_sound != nullptr)
    whistle_sound->stop();
  if (phase_aura != nullptr)
    phase_aura->set_emitting(false);
  if (phase_sparks != nullptr)
    phase_sparks->set_emitting(false);
  MusicManager::end_boss(this, false, 1.4f);
  MusicManager::play_sfx(this, "res://audio/sfx/silbon_death.ogg", -1.5f, 0.98f, 1.02f);
  const Vector3 here = get_global_position();
  VfxHelper::spawn_spectral_pillar(this, here, Color(1.f, 0.92f, 0.64f, 0.96f), Color(0.95f, 0.68f, 0.28f, 0.84f), 2.4f, 10.f, 1.85f, false);
  VfxHelper::spawn_sonic_rings(this, here, Color(1.f, 0.88f, 0.56f, 0.92f), 9.2f, 4, 0.95f);
  VfxHelper::spawn_sprite_burst(this, here + Vector3(0.f, 1.4f, 0.f), VfxHelper::SpriteKind::SoftGlow, Color(1.f, 0.92f, 0.62f, 0.95f), Color(0.95f, 0.62f, 0.24f, 0.f), 42, 4.6f, 0.42f, 1.55f, 1.8f, true, true, 1.5f);
  VfxHelper::spawn_boss_dust_dissolve(
    this,
    model,
    Color(0.76f, 0.78f, 0.84f, 0.86f),
    Color(1.f, 0.90f, 0.62f, 0.94f),
    2.7f,
    0.95f,
    2.6f,
    0.85f,
    2.45f);
  death_timer = 0.f;
  remove_from_group("targets");
  set_collision_layer(0);
  set_collision_mask(LEVEL_MASK);
  set_velocity(Vector3());
  animator->set_speed_scale(1.f);
  play(death_clip, BLEND_ACTION);
  emit_signal("defeated");
}

void SilbonEnemy::burn(int damage)
{
  if (health.dead())
    return;
  receive_damage(damage, Vector3(), aim_point(), true);
  if (health.dead())
    fall();
}

int SilbonEnemy::reward_lochas() const
{
  return player != nullptr ? player->progress().bounty(SILBON_REWARD) : SILBON_REWARD;
}

void SilbonEnemy::pay_the_player()
{
  player->earn(SILBON_REWARD);
  player->unlock_bestiary("silbon");
  const float fight_sec = MAX(boss_fight_time, 1.f);
  const int fight_dmg = MAX(0, player->combat_profile_data().damage_taken - boss_start_damage);
  BossRecordsFile::record_victory(
    "El Silbón",
    player->progress().player_name().c_str(),
    fight_sec,
    fight_dmg,
    boss_fight_deaths);

  // El Silbón always yields the gaita vinyl (the music he stole); the mother's photo awaits ahead.
  const Ref<PackedScene> scene = ResourceLoader::get_singleton()->load("res://scenes/world/loot_pickup.tscn");
  LootPickup * pickup = Object::cast_to<LootPickup>(scene->instantiate());
  pickup->set_item_key("gaita_vinyl");
  get_parent()->add_child(pickup);
  pickup->set_global_position(get_global_position());
}

bool SilbonEnemy::beaten() const
{
  return player != nullptr && player->progress().inflation_frozen(SILBON_ZONE);
}

bool SilbonEnemy::sees_player() const
{
  const Vector3 from = aim_point();
  const Vector3 to = player->get_global_position() + PLAYER_CHEST;
  return get_world_3d()->get_direct_space_state()->intersect_ray(PhysicsRayQueryParameters3D::create(from, to, LEVEL_MASK)).is_empty();
}

void SilbonEnemy::go_down(float delta)
{
  vertical_speed = is_on_floor() ? 0.f : vertical_speed - GRAVITY * delta;
  set_velocity(Vector3(0, vertical_speed, 0));
  move_and_slide();
  death_timer += delta;
  if (death_timer >= 3.6f)
    queue_free();
}

void SilbonEnemy::reset()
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
  ai.reset();
  add_to_group("targets");
  set_collision_layer(BODY_LAYERS);
  set_collision_mask(BODY_MASK);

  triggered = false;
  aware = false;
  sees_target = false;
  fighting = false;
  if (boss_fight_active && player != nullptr && player->progress().deaths() > boss_start_deaths)
    boss_fight_deaths += (player->progress().deaths() - boss_start_deaths);
  boss_fight_active = false;
  boss_fight_time = 0.f;
  cinematic_pose_active = false;
  eye_override = false;
  enrage_roared = false;
  bone_thrown = false;
  struck_window = -1;
  lost_time = 0.f;
  intent = MoveIntent::Watch;
  attack_wait = SilbonAI::wait_max_for(SilbonPhase::Phase1);
  whistle_cooldown = 1.5f;
  think_time = THINK_TIME;
  sight_time = 0.f;
  applied_slow = 1.f;
  current_clip = StringName();

  if (whistle_sound != nullptr)
    whistle_sound->stop();
  MusicManager::end_boss(this, true, 1.0f);

  set_global_position(spawn_point);
  set_velocity(Vector3());
  last_seen = spawn_point;
  facing_yaw = spawn_yaw;
  model->set_rotation(Vector3(0, facing_yaw, 0));
  animator->set_speed_scale(1.f);
  update_phase_hud(false);
  play(idle_clip, 0.f);
}

void SilbonEnemy::aim_step()
{
  to_player = player->get_global_position() - get_global_position();
  if (motion_track < 0 || !motion_animation.is_valid())
  {
    step_scale = 1.f;
    return;
  }
  const float length = to_player.slide(UP).length();
  const float clip_step = motion_animation->position_track_interpolate(motion_track, motion_animation->get_length()).length();
  step_scale = clip_step > 0.05f ? PlayerActions::step_scale(length - STRIKE_REACH, clip_step) : 1.f;
}

Vector3 SilbonEnemy::root_motion_step(float delta) const
{
  const float now = actions.elapsed();
  return motion_animation->position_track_interpolate(motion_track, now + delta) -
         motion_animation->position_track_interpolate(motion_track, now);
}

Vector3 SilbonEnemy::path_direction()
{
  const Vector3 here = get_global_position();
  Vector3 step = (navigator->get_next_path_position() - here).slide(UP);
  if (step.length_squared() < MIN_PATH_STEP_SQUARED)
    step = (navigator->get_target_position() - here).slide(UP);
  return step.normalized();
}

Vector3 SilbonEnemy::walk_velocity()
{
  Vector3 toward = to_player.slide(UP);
  const float length = toward.length();
  if (length < 0.01f)
    return Vector3();
  toward /= length;

  switch (intent)
  {
    case MoveIntent::Watch:
      return Vector3();
    case MoveIntent::Approach:
      return path_direction() * (length > RUN_FROM ? RUN_SPEED : WALK_SPEED);
    case MoveIntent::Investigate:
    {
      const float left = (last_seen - get_global_position()).slide(UP).length();
      if (left * left <= ARRIVE_SQUARED)
        return Vector3();
      return path_direction() * (left > RUN_FROM ? RUN_SPEED : WALK_SPEED);
    }
    case MoveIntent::Circle:
    {
      const Vector3 around = toward.cross(UP) * circle_side;
      const float in_out = CLAMP((length - CIRCLE_GAP) * CIRCLE_IN_OUT, -1.f, 1.f);
      return (around + toward * in_out).normalized() * CIRCLE_SPEED;
    }
  }
  return Vector3();
}

void SilbonEnemy::turn(float delta)
{
  if (actions.attacking() && !actions.tracking())
    return;

  const bool facing_player = actions.attacking() || actions.current() == EnemyAction::Whistle ||
                             actions.current() == EnemyAction::Enrage || intent == MoveIntent::Circle ||
                             (aware && intent == MoveIntent::Watch);
  const Vector3 live_to_player = player->get_global_position() - get_global_position();
  Vector3 facing = facing_player ? live_to_player : get_velocity();
  if (!facing_player && aware && facing.slide(UP).is_zero_approx())
    facing = live_to_player;
  if ((!aware && intent == MoveIntent::Watch && !facing_player) || facing.slide(UP).is_zero_approx())
    return;

  const float wanted = Math::atan2(facing.x, facing.z);
  const float rate = actions.attacking() ? TRACK_RATE : TURN_RATE;
  facing_yaw = Math::lerp_angle(facing_yaw, wanted, damp(rate, delta));
  model->set_rotation(Vector3(0, facing_yaw, 0));
}

void SilbonEnemy::play_locomotion(const Vector3 & velocity)
{
  if (intent == MoveIntent::Circle && circle_time <= 0.f)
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

  if (intent != MoveIntent::Circle)
  {
    const bool running = speed > (WALK_SPEED + RUN_SPEED) * 0.5f;
    play_stride(running ? run_clip : walk_clip, running ? RUN_SPEED : WALK_SPEED);
    return;
  }

  const Vector3 local = velocity.rotated(UP, -facing_yaw);
  const bool back = local.z < 0.f && Math::abs(local.z) >= Math::abs(local.x);
  if (Math::abs(local.z) >= Math::abs(local.x))
    play_stride(back ? walk_back_clip : walk_clip, back ? BACK_SPEED : CIRCLE_SPEED);
  else
    play_stride(local.x > 0.f ? strafe_left_clip : strafe_right_clip, CIRCLE_SPEED);
}

void SilbonEnemy::play(const StringName & clip, float blend)
{
  if (clip != current_clip)
  {
    animator->play(clip, blend);
    animator->seek(0.0); // Ensures replaying the same clip restarts cleanly from frame 0.
    current_clip = clip;
  }
}
