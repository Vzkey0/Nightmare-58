#include "silbon_enemy.hpp"
#include "bone_projectile.hpp"
#include "entity_distance.hpp"
#include <game/player/player_controller.hpp>
#include <game/ui/stat_bar.hpp>
#include <game/ui/ui_palette.hpp>
#include <game/world/loot_pickup.hpp>

#include <core/player/player_actions.hpp>
#include <core/progression/item_catalog.hpp>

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
  phase_label = Object::cast_to<Label>(get_node_or_null("BarLayer/HealthBar/PhaseLabel"));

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

  update_phase_hud(false);
  play(idle_clip, 0.f);
  if (beaten())
    queue_free();
}

void SilbonEnemy::_exit_tree()
{
  end_attack();
}

void SilbonEnemy::_process(double delta)
{
  update_health_bar(static_cast<float>(delta));
  if (eyes.is_valid())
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

  if (actions.current() == EnemyAction::Dead)
  {
    applied_slow = 1.f;
    go_down(real_delta);
    return;
  }

  update_whistle(real_delta);

  // Mid-enrage roar SFX + shockwave burst when he rises to full height.
  if (actions.current() == EnemyAction::Enrage && !enrage_roared && actions.elapsed() >= ENRAGE_ROAR_TIME)
  {
    enrage_roared = true;
    if (scream_sound != nullptr)
      scream_sound->play();
    if (scream_wave != nullptr)
      scream_wave->restart();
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
    const EnemyAction picked = ai.select_attack(distance);
    if (picked != EnemyAction::None)
    {
      ai.commit_attack(picked);
      start_attack(picked);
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

void SilbonEnemy::notice()
{
  triggered = true;
  aware = true;
  fighting = true;
  actions.start(EnemyAction::Whistle);
  play(whistle_clip, BLEND_ACTION);
  animator->set_speed_scale(1.f);

  if (whistle_sound != nullptr)
  {
    whistle_sound->set_volume_db(WHISTLE_DB_BASE + SilbonAI::inverted_whistle_db(distance));
    whistle_sound->play();
    whistle_cooldown = WHISTLE_PAUSE_P1;
  }
}

void SilbonEnemy::start_enrage()
{
  end_attack();
  enrage_roared = false;
  actions.start(EnemyAction::Enrage);
  play(enrage_clip, BLEND_ACTION);
  animator->set_speed_scale(1.f);
  update_phase_hud(true);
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
  play(clip, BLEND_ACTION);
  animator->set_speed_scale(1.f);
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

  switch (current)
  {
    case EnemyAction::SilbonRake:
    case EnemyAction::SilbonLunge:
      if (entered && claw_sound != nullptr)
        claw_sound->play();
      hit_player_with(claw_hitbox, window, damage);
      break;

    case EnemyAction::SackSweep:
      if (entered && sack_sound != nullptr)
        sack_sound->play();
      hit_player_with(sack_hitbox, window, damage);
      break;

    case EnemyAction::SackSlam:
      if (entered)
      {
        if (sack_sound != nullptr)
          sack_sound->play();
        if (slam_dust != nullptr)
          slam_dust->restart();
      }
      hit_player_with(sack_hitbox, window, damage);
      hit_player_with(slam_hitbox, window, damage);
      break;

    case EnemyAction::Flurry:
      if (window < 2)
      {
        if (entered && claw_sound != nullptr)
          claw_sound->play();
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
      }
      hit_player_with(scream_hitbox, window, damage);
      break;

    case EnemyAction::BoneThrow:
      if (!bone_thrown)
      {
        bone_thrown = true;
        if (throw_sound != nullptr)
          throw_sound->play();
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
  Color badge_color(0.88f, 0.84f, 0.74f);
  String text = String::utf8("FASE I");

  if (p == SilbonPhase::Phase2)
  {
    bar_color = BAR_COLOR_P2;
    eye_color = EYE_COLOR_P2;
    badge_color = Color(1.f, 0.74f, 0.3f);
    text = String::utf8("FASE II — FURIA");
  }
  else if (p == SilbonPhase::Phase3)
  {
    bar_color = BAR_COLOR_P3;
    eye_color = EYE_COLOR_P3;
    badge_color = Color(1.f, 0.28f, 0.24f);
    text = String::utf8("FASE III — EL SILBIDO");
  }

  if (boss_bar != nullptr)
    boss_bar->set_fill_color(bar_color);
  if (eyes.is_valid())
    eyes->set_emission(eye_color);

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
  lost_time = 0.f;
  last_seen = attacker;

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
  end_attack();
  actions.die();
  statuses.clear();
  pay_the_player();
  if (whistle_sound != nullptr)
    whistle_sound->stop();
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

  Vector3 facing = to_player;
  const bool facing_player = actions.attacking() || actions.current() == EnemyAction::Whistle ||
                             actions.current() == EnemyAction::Enrage || intent == MoveIntent::Circle;
  if (!facing_player)
    facing = get_velocity();
  if ((intent == MoveIntent::Watch && !facing_player) || facing.slide(UP).is_zero_approx())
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

  if (intent != MoveIntent::Circle)
  {
    const bool running = speed > (WALK_SPEED + RUN_SPEED) * 0.5f;
    play(running ? run_clip : walk_clip, BLEND_MOVE);
    animator->set_speed_scale(speed / (running ? RUN_SPEED : WALK_SPEED));
    return;
  }

  const Vector3 local = velocity.rotated(UP, -facing_yaw);
  const bool back = local.z < 0.f && Math::abs(local.z) >= Math::abs(local.x);
  if (Math::abs(local.z) >= Math::abs(local.x))
    play(back ? walk_back_clip : walk_clip, BLEND_MOVE);
  else
    play(local.x > 0.f ? strafe_left_clip : strafe_right_clip, BLEND_MOVE);
  animator->set_speed_scale(speed / (back ? BACK_SPEED : CIRCLE_SPEED));
}

void SilbonEnemy::play(const StringName & clip, float blend)
{
  if (clip != current_clip)
  {
    animator->play(clip, blend);
    current_clip = clip;
  }
}
