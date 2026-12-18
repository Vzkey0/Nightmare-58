#include "player_internal.hpp"

using namespace godot;
using namespace PlayerInternal;

// PlayerController: combat actions, hitboxes, weapon effects, thrown machete, rage, coat, and lock-on.

void PlayerController::start_action(const Vector3 & wish)
{
  if (wish.length_squared() > 0.01f)
    target_yaw = Math::atan2(wish.x, wish.z);

  land_time = 0.f;
  flourish_time = 0.f;
  step_scale = 1.f;
  animator->set_speed_scale(1.f);
  current_clip = StringName(); // An action always starts its clip over, even the one running.
  chain = 1 - chain;
  hitbox->clear_exceptions();

  switch (actions.current())
  {
    case PlayerAction::Dodge:
      play(dodge_clip[chain], BLEND_TO_DODGE);
      motion_animation = dodge_animation;
      motion_track = dodge_root_track;
      kick_dust(get_global_position());
      roll_sound->play();
      combat_profile.record_dodge();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_dodge();
      break;
    case PlayerAction::Attack:
    case PlayerAction::Attack2:
    case PlayerAction::Attack3:
      play(attack_clip[actions.combo_step()], BLEND_TO_ATTACK);
      motion_animation = attack_animation[actions.combo_step()];
      motion_track = attack_root_track[actions.combo_step()];
      bend_towards_target(wish);
      if (actions.current() == PlayerAction::Attack3)
        combat_profile.record_combo_finisher();
      else
        combat_profile.record_light_attack();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_light_attack();
      break;
    case PlayerAction::RollAttack:
      play(attack_roll_clip, BLEND_TO_ATTACK);
      motion_animation = roll_attack_animation;
      motion_track = roll_attack_root_track;
      bend_towards_target(wish);
      combat_profile.record_roll_attack();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_light_attack();
      break;
    case PlayerAction::RunAttack:
      play(attack_run_clip, BLEND_TO_ATTACK);
      motion_animation = run_attack_animation;
      motion_track = run_attack_root_track;
      bend_towards_target(wish);
      combat_profile.record_run_attack();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_light_attack();
      break;
    case PlayerAction::HeavyAttack:
      play(attack_heavy_clip, BLEND_TO_ATTACK);
      motion_animation = heavy_attack_animation;
      motion_track = heavy_attack_root_track;
      bend_towards_target(wish);
      combat_profile.record_heavy_attack();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_heavy_attack();
      break;
    case PlayerAction::UseItem:
      item_in_use = save.quick_slots().current();
      if (item_in_use == ItemCatalog::FIRE_GREASE || item_in_use == ItemCatalog::ICE_GREASE || item_in_use == ItemCatalog::HOLY_WATER)
        play(grease_clip, BLEND_TO_ITEM);
      else
        play(item_in_use == ItemCatalog::CANDLE ? use_candle_clip : drink_clip, BLEND_TO_ITEM);
      cup->set_visible(item_in_use == ItemCatalog::COFFEE);
      candle->set_visible(item_in_use == ItemCatalog::CANDLE);
      save.inventory().remove(item_in_use);
      refresh_hud();
      return;
    case PlayerAction::Throw:
      play(throw_clip, BLEND_TO_ATTACK);
      if (locked_target() != nullptr)
        target_yaw = yaw_towards(locked_target());
      combat_profile.record_machete_throw();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_thrown_machete();
      break;
    case PlayerAction::Jump:
      vertical_speed = JUMP_SPEED;
      air_time = COYOTE_TIME;
      play(jump_clip, BLEND_TO_DODGE);
      combat_profile.record_jump();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_jump();
      break;
    default:
      play(attack_air_clip, BLEND_TO_ATTACK);
      combat_profile.record_air_attack();
      profile_dirty = true;
      if (tutorial != nullptr)
        tutorial->notify_light_attack();
      break;
  }

  if (actions.stepping_attack() || actions.current() == PlayerAction::AirAttack)
    animator->set_speed_scale(save.stats().attack_rate());
}

void PlayerController::bend_towards_target(const Vector3 & wish)
{
  // A locked target wins over the direction pushed and over anyone closer: that blow is aimed at it.
  const CombatTarget * locked = locked_target();
  Vector3 closest;
  float distance = MAGNET_RANGE;
  if (locked != nullptr)
  {
    target_yaw = yaw_towards(locked);
    closest = (locked->get_global_position() - get_global_position()).slide(UP);
    distance = closest.length();
    if (distance >= MAGNET_RANGE)
      return;
  }
  else
  {
    const Vector3 heading = wish.length_squared() > 0.01f ? wish.normalized() : MODEL_FORWARD.rotated(UP, facing_yaw);
    const TypedArray<Node> targets = get_tree()->get_nodes_in_group("targets");
    for (int i = 0; i < targets.size(); ++i)
    {
      const Vector3 offset = (Object::cast_to<Node3D>(targets[i])->get_global_position() - get_global_position()).slide(UP);
      const float length = offset.length();
      if (length < distance && offset.dot(heading) > MAGNET_COS * length)
      {
        closest = offset;
        distance = length;
      }
    }
    if (distance == MAGNET_RANGE)
      return;
  }

  target_yaw = Math::atan2(closest.x, closest.z);
  const float clip_step = motion_animation->position_track_interpolate(motion_track, motion_animation->get_length()).length();
  step_scale = PlayerActions::step_scale(distance - STRIKE_REACH, clip_step);
}

void PlayerController::hit_targets()
{
  // Asked on each tick: an Area3D on an animated bone reports nothing for a swing this fast.
  hitbox->force_shapecast_update();
  const float blow = PlayerActions::timing(actions.current()).damage * blow_scale();
  for (int i = 0; i < hitbox->get_collision_count(); ++i)
  {
    CombatTarget * target = Object::cast_to<CombatTarget>(hitbox->get_collider(i));
    if (target != nullptr)
    {
      const int damage = blow_on(target, blow);
      const Vector3 hit_point = hitbox->get_collision_point(i);
      target->take_hit(damage, get_global_position(), hit_point);
      coat_target(target);
      if (coat.active() || rage.active())
      {
        const Color c0 = weapon_vfx_color();
        const bool is_fire = (coat.active() && coat.kind() == Status::Burn) || rage.active();
        const Vector3 away = (hit_point - get_global_position()).normalized();
        VfxHelper::spawn_hit_impact(this, hit_point, away, c0, 1.35f, is_fire);
        if (coat.active() && coat.kind() == Status::Chill)
          VfxHelper::spawn_sprite_burst(this, hit_point, VfxHelper::SpriteKind::SparkBolt, c0, Color(0.25f, 0.58f, 0.95f, 0.f), 12, 5.0f, 0.42f, 0.42f, -1.5f, true);
        else if (coat.active() && coat.kind() == Status::Holy)
          VfxHelper::spawn_sprite_burst(this, hit_point, VfxHelper::SpriteKind::FlareStar, c0, Color(1.f, 0.82f, 0.32f, 0.f), 10, 3.8f, 0.44f, 0.45f, 0.8f, true);
        VfxHelper::spawn_flash_light(this, hit_point, c0, 3.2f, 6.2f, 0.2f);
      }
      dealt(damage);
      feel_hit(damage);
      hit_sound->play();
    }
    // Skipped until the next action, so one swing hits a target once.
    hitbox->add_exception_rid(hitbox->get_collider_rid(i));
  }
}

void PlayerController::update_weapon_effects(float delta)
{
  const PlayerAction action = actions.current();
  const Color wcol = weapon_vfx_color();
  const Transform3D blade = hitbox->get_global_transform();
  const Vector3 tip = blade.xform(Vector3(0, BLADE_HALF, 0));
  const bool whirling = action == PlayerAction::Attack3 && actions.elapsed() >= WHIRL_START &&
                        actions.elapsed() < PlayerActions::timing(action).hit_end;
  if (whirling || actions.hitting())
  {
    trail->set_tint(wcol);
    trail->add_sample(blade.origin, tip);
  }

  const ActionTiming & timing = PlayerActions::timing(action);
  const float time = actions.elapsed();
  if (time >= timing.hit_start && time - delta < timing.hit_start && timing.hit_end > timing.hit_start)
  {
    (timing.damage >= HEAVY_DAMAGE ? heavy_swing_sound : swing_sound)->play();
    const Vector3 fwd = MODEL_FORWARD.rotated(UP, facing_yaw);
    const Vector3 swing_pos = get_global_position() + Vector3(0.f, 1.08f, 0.f) + fwd * 0.62f;
    switch (action)
    {
      case PlayerAction::Attack:
        VfxHelper::spawn_slash_arc(this, swing_pos, facing_yaw, 0.34f, 1.32f, wcol, VfxHelper::SlashStyle::Blade, 0.22f, false);
        break;
      case PlayerAction::Attack2:
        VfxHelper::spawn_slash_arc(this, swing_pos, facing_yaw, -0.34f, 1.36f, wcol, VfxHelper::SlashStyle::Blade, 0.22f, true);
        break;
      case PlayerAction::Attack3:
        VfxHelper::spawn_slash_arc(this, swing_pos, facing_yaw, 0.08f, 1.68f, wcol, VfxHelper::SlashStyle::HeavyBlade, 0.28f, false);
        break;
      case PlayerAction::HeavyAttack:
        VfxHelper::spawn_slash_arc(this, swing_pos + fwd * 0.15f, facing_yaw, 0.18f, 1.85f, wcol, VfxHelper::SlashStyle::HeavyBlade, 0.30f, false);
        break;
      case PlayerAction::RunAttack:
        VfxHelper::spawn_slash_arc(this, swing_pos, facing_yaw, 0.f, 1.55f, wcol, VfxHelper::SlashStyle::LungePierce, 0.24f, false);
        break;
      case PlayerAction::RollAttack:
        VfxHelper::spawn_slash_arc(this, swing_pos - Vector3(0.f, 0.18f, 0.f), facing_yaw, -0.14f, 1.44f, wcol, VfxHelper::SlashStyle::Blade, 0.22f, true);
        break;
      case PlayerAction::AirAttack:
        VfxHelper::spawn_slash_arc(this, swing_pos, facing_yaw, 1.15f, 1.62f, wcol, VfxHelper::SlashStyle::HeavyBlade, 0.26f, false);
        break;
      default:
        break;
    }
  }
  if (action == PlayerAction::Attack3 && time >= WHIRL_START && time - delta < WHIRL_START)
    heavy_swing_sound->play();

  if (!actions.hit_ground(delta) || action == PlayerAction::UseItem || action == PlayerAction::Throw)
    return;
  if (action == PlayerAction::Dodge)
  {
    kick_dust(get_global_position());
    roll_land_sound->play();
    return;
  }
  const Vector3 slam_at(tip.x, get_global_position().y, tip.z);
  kick_dust(slam_at);
  slam_sound->play();
  VfxHelper::spawn_ground_slam(this, slam_at, wcol, Color(0.56f, 0.50f, 0.44f, 0.70f), 3.3f, 0.40f);
  camera_shake = MIN(camera_shake + SLAM_SHAKE, 1.f);
  camera_kick = 1.f;
}

void PlayerController::kick_dust(const Vector3 & where)
{
  dust->set_global_position(where);
  dust->restart();
  VfxHelper::spawn_sprite_burst(
    this,
    where + Vector3(0.f, 0.12f, 0.f),
    VfxHelper::SpriteKind::SmokePuff,
    Color(0.64f, 0.58f, 0.50f, 0.52f),
    Color(0.32f, 0.28f, 0.25f, 0.f),
    8,
    2.2f,
    0.46f,
    0.55f,
    -0.8f,
    false);
}

void PlayerController::feel_hit(int damage)
{
  camera_shake = MIN(camera_shake + damage * SHAKE_PER_DAMAGE, 1.f);

  Engine::get_singleton()->set_time_scale(HITSTOP_TIME_SCALE);
  Ref<SceneTreeTimer> timer = get_tree()->create_timer(damage * HITSTOP_PER_DAMAGE, true, false, true);
  timer->connect("timeout", callable_mp(this, &PlayerController::end_hitstop));
}

void PlayerController::end_hitstop()
{
  Engine::get_singleton()->set_time_scale(1.0);
}

void PlayerController::take_hit(int raw_damage, const Vector3 & attacker)
{
  if (actions.invulnerable() || cutscene_active)
    return;
  const int damage = Math::round(raw_damage * rage.damage_taken_scale());
  if (save.has_skill(MacheteSkill::RAGE))
    rage.take(damage);

  const Vector3 away = (get_global_position() - attacker).slide(UP).normalized();
  target_yaw = Math::atan2(-away.x, -away.z);
  set_velocity(away * HURT_PUSH);
  land_time = 0.f;
  flourish_time = 0.f;
  animator->set_speed_scale(1.f);
  feel_hit(damage);
  hit_sound->play();
  MusicManager::play_sfx(this, "res://audio/sfx/player_hurt.ogg", -4.f, 0.92f, 1.08f);
  const Vector3 hit_center = get_global_position() + Vector3(0.f, 1.1f, 0.f);
  VfxHelper::spawn_hit_impact(this, hit_center, away, Color(0.95f, 0.14f, 0.16f, 0.96f), 1.25f, false);
  VfxHelper::spawn_sprite_burst(this, hit_center, VfxHelper::SpriteKind::SmokeWisp, Color(0.75f, 0.10f, 0.12f, 0.72f), Color(0.24f, 0.03f, 0.04f, 0.f), 12, 3.8f, 0.46f, 0.46f, -3.5f, false);
  VfxHelper::spawn_flash_light(this, hit_center, Color(0.95f, 0.18f, 0.16f), 2.4f, 4.8f, 0.18f);

  health.damage(damage);
  combat_profile.record_hit_taken(damage);
  profile_dirty = true;
  if (health.dead())
  {
    combat_profile.record_death();
    flush_combat_profile();
    MusicManager::play_sfx(this, "res://audio/sfx/player_death.ogg", -2.5f, 0.98f, 1.02f);
    actions.die();
    release_lock();
    death_phase = DeathPhase::WaitingRevive;
    death_timer = 0.f;
    if (tutorial != nullptr)
      tutorial->set_visible(false);
    Input::get_singleton()->set_mouse_mode(Input::MOUSE_MODE_VISIBLE);
    coat.clear();
    rage.reset();
    feast_time = 0.f;
    sweet_time = 0.f;
    drop_thrown_machete();
    current_clip = StringName();
    play(death_clip, BLEND_TO_DEATH);
    clear_dropped_lochas();
    const Vector3 where = get_global_position();
    save.die(where.x, where.y, where.z);
    SaveFile::write(save);
    refresh_hud();
    return;
  }
  actions.hurt();
  current_clip = StringName();
  play(hurt_clip, BLEND_TO_DODGE);
}

void PlayerController::use_item()
{
  if (item_in_use == ItemCatalog::COFFEE)
  {
    health.heal(COFFEE_HEAL);
    combat_profile.record_coffee_heal();
    profile_dirty = true;
    if (tutorial != nullptr)
      tutorial->notify_used_coffee();
    MusicManager::play_sfx(this, "res://audio/sfx/coffee_drink.ogg", -3.5f, 0.96f, 1.04f);
    VfxHelper::spawn_sprite_burst(this, get_global_position() + Vector3(0.f, 0.5f, 0.f), VfxHelper::SpriteKind::SoftGlow, Color(0.55f, 0.98f, 0.58f, 0.95f), Color(1.f, 0.88f, 0.42f, 0.f), 22, 2.6f, 0.36f, 0.85f, 1.3f, true, true, 0.75f);
    VfxHelper::spawn_shockwave(this, get_global_position(), Color(0.52f, 0.95f, 0.55f, 0.65f), 0.3f, 2.2f, 0.45f);
    VfxHelper::spawn_flash_light(this, get_global_position() + Vector3(0.f, 1.2f, 0.f), Color(0.85f, 0.95f, 0.55f), 2.4f, 5.5f, 0.42f);
  }
  else if (item_in_use == ItemCatalog::CANDLE)
  {
    MusicManager::play_sfx(this, "res://audio/sfx/candle_use.ogg", -3.f, 0.98f, 1.02f);
    VfxHelper::spawn_spectral_pillar(this, get_global_position(), Color(1.f, 0.88f, 0.45f, 0.92f), Color(1.f, 0.48f, 0.16f, 0.8f), 1.15f, 5.2f, 0.95f, true);
    set_global_position(spawn_point);
    set_velocity(Vector3());
    camera_focus = spawn_point + UP * CAMERA_HEIGHT;
    if (camera_pivot != nullptr)
    {
      camera_pivot->set_global_position(camera_focus);
      camera_pivot->reset_physics_interpolation();
    }
    reset_physics_interpolation();
    release_lock();
    SaveFile::write(save);
    VfxHelper::spawn_spectral_pillar(this, spawn_point, Color(1.f, 0.88f, 0.45f, 0.92f), Color(1.f, 0.48f, 0.16f, 0.8f), 1.15f, 5.2f, 0.95f, true);
  }
  else if (item_in_use == ItemCatalog::FIRE_GREASE || item_in_use == ItemCatalog::ICE_GREASE || item_in_use == ItemCatalog::HOLY_WATER)
  {
    const Status kind = item_in_use == ItemCatalog::FIRE_GREASE ? Status::Burn
                      : item_in_use == ItemCatalog::ICE_GREASE ? Status::Chill : Status::Holy;
    coat.apply(kind); // Replaces whatever coat was on: one at a time.
    SaveFile::write(save);
    if (tutorial != nullptr)
      tutorial->notify_used_grease();
    const Vector3 blade_pos = weapon_bone != nullptr ? weapon_bone->get_global_position() : get_global_position() + Vector3(0.f, 1.1f, 0.f);
    if (kind == Status::Burn)
    {
      MusicManager::play_sfx(this, "res://audio/sfx/grease_fire.ogg", -3.f, 0.96f, 1.04f);
      VfxHelper::spawn_sprite_burst(this, blade_pos, VfxHelper::SpriteKind::FlameBurst, Color(1.f, 0.56f, 0.12f, 0.96f), Color(0.85f, 0.14f, 0.04f, 0.f), 22, 3.8f, 0.48f, 0.62f, 1.6f, true);
      VfxHelper::spawn_shockwave(this, get_global_position(), Color(1.f, 0.46f, 0.10f, 0.72f), 0.35f, 2.6f, 0.4f);
      VfxHelper::spawn_flash_light(this, blade_pos, Color(1.f, 0.5f, 0.12f), 3.0f, 6.0f, 0.38f);
    }
    else if (kind == Status::Chill)
    {
      MusicManager::play_sfx(this, "res://audio/sfx/grease_ice.ogg", -3.f, 0.96f, 1.04f);
      VfxHelper::spawn_sprite_burst(this, blade_pos, VfxHelper::SpriteKind::SparkBolt, Color(0.62f, 0.94f, 1.f, 0.96f), Color(0.24f, 0.52f, 0.92f, 0.f), 22, 3.8f, 0.48f, 0.62f, -0.8f, true);
      VfxHelper::spawn_shockwave(this, get_global_position(), Color(0.50f, 0.88f, 1.f, 0.72f), 0.35f, 2.6f, 0.4f);
      VfxHelper::spawn_flash_light(this, blade_pos, Color(0.55f, 0.88f, 1.f), 3.0f, 6.0f, 0.38f);
    }
    else
    {
      MusicManager::play_sfx(this, "res://audio/sfx/chapel_rest.ogg", -4.f, 1.15f, 1.22f);
      VfxHelper::spawn_sprite_burst(this, blade_pos, VfxHelper::SpriteKind::FlareStar, Color(1.f, 0.95f, 0.62f, 0.96f), Color(1.f, 0.82f, 0.32f, 0.f), 20, 3.2f, 0.44f, 0.68f, 1.1f, true);
      VfxHelper::spawn_shockwave(this, get_global_position(), Color(1.f, 0.92f, 0.58f, 0.75f), 0.35f, 2.8f, 0.44f);
      VfxHelper::spawn_flash_light(this, blade_pos, Color(1.f, 0.92f, 0.58f), 3.0f, 6.2f, 0.38f);
    }
  }
  else if (item_in_use == ItemCatalog::HALLACA)
  {
    health.restore();
    feast_time = HALLACA_TIME;
    SaveFile::write(save);
    MusicManager::play_sfx(this, "res://audio/sfx/coffee_drink.ogg", -3.f, 0.9f, 0.96f);
    VfxHelper::spawn_burst(this, get_global_position() + Vector3(0.f, 0.6f, 0.f), Color(1.f, 0.82f, 0.32f, 0.95f), Color(0.45f, 0.95f, 0.45f, 0.f), 28, 3.2f, 0.09f, 0.85f, 1.2f, true);
    VfxHelper::spawn_flash_light(this, get_global_position() + Vector3(0.f, 1.2f, 0.f), Color(1.f, 0.82f, 0.35f), 2.8f, 6.f, 0.45f);
  }
  else if (item_in_use == ItemCatalog::PAPELON)
  {
    actions.refill_stamina();
    sweet_time = PAPELON_TIME;
    SaveFile::write(save);
    MusicManager::play_sfx(this, "res://audio/sfx/coffee_drink.ogg", -3.5f, 1.05f, 1.12f);
    VfxHelper::spawn_burst(this, get_global_position() + Vector3(0.f, 0.6f, 0.f), Color(0.95f, 0.78f, 0.35f, 0.95f), Color(0.42f, 0.88f, 1.f, 0.f), 22, 3.0f, 0.08f, 0.75f, 1.3f, true);
  }
  item_in_use = NO_ITEM;
}

void PlayerController::launch_machete()
{
  // At the locked target's chest, or straight ahead at the height of the hand.
  const CombatTarget * locked = locked_target();
  const Vector3 from = weapon_bone->get_global_position();
  const Vector3 direction = locked != nullptr ? locked->aim_point() - from
                                              : MODEL_FORWARD.rotated(UP, facing_yaw);
  thrown = memnew(ThrownMachete);
  get_parent()->add_child(thrown);
  thrown->launch(this, machete, machete_from_bone, hitbox, weapon_bone, direction);
  machete->set_visible(false);
  actions.release_weapon();
  heavy_swing_sound->play();
  MusicManager::play_sfx(this, "res://audio/sfx/machete_throw.ogg", -3.5f, 0.96f, 1.06f);
}

void PlayerController::throw_hit(CombatTarget * target, const Vector3 & point)
{
  const int damage = blow_on(target, ThrownWeapon::DAMAGE * blow_scale() * save.throw_scale());
  target->take_hit(damage, get_global_position(), point);
  coat_target(target);
  if (coat.active() || rage.active())
  {
    const Color c0 = weapon_vfx_color();
    const bool is_fire = (coat.active() && coat.kind() == Status::Burn) || rage.active();
    VfxHelper::spawn_hit_impact(this, point, (point - get_global_position()).normalized(), c0, 1.3f, is_fire);
  }
  dealt(damage);
  // No hitstop: the blow lands away from the player, who is not the one feeling it.
  camera_shake = MIN(camera_shake + damage * SHAKE_PER_DAMAGE * 0.5f, 1.f);
  hit_sound->play();
}

void PlayerController::catch_machete()
{
  thrown = nullptr;
  machete->set_visible(true);
  MusicManager::play_sfx(this, "res://audio/sfx/machete_catch.ogg", -4.f, 0.95f, 1.05f);
  if (!actions.catch_weapon())
    return;
  current_clip = StringName();
  play(catch_clip, BLEND_TO_DODGE);
  animator->set_speed_scale(1.f);
  swing_sound->play();
}

// On death the machete is simply back in the hand: the flight would outlive the player.
void PlayerController::drop_thrown_machete()
{
  if (thrown != nullptr)
    thrown->queue_free();
  thrown = nullptr;
  machete->set_visible(true);
}

// Every bonus a blow carries, from the chapel, the bachaquero and the Arrechera.
float PlayerController::blow_scale() const
{
  return save.stats().damage_scale() * save.machete_damage_scale() * save.outfit_damage_scale() * rage.damage_dealt_scale();
}

int PlayerController::blow_on(const CombatTarget * target, float damage) const
{
  const bool blessed = coat.active() && coat.kind() == Status::Holy && target->is_in_group("unholy");
  return Math::round(blessed ? damage * HOLY_DAMAGE : damage);
}

void PlayerController::coat_target(CombatTarget * target) const
{
  if (coat.active() && coat.kind() != Status::Holy)
    target->apply_status(coat.kind());
}

void PlayerController::dealt(int damage)
{
  combat_profile.record_hit_landed(damage);
  profile_dirty = true;
  if (save.has_skill(MacheteSkill::RAGE))
    rage.deal(damage);
}

Color PlayerController::weapon_vfx_color() const
{
  if (coat.active())
  {
    if (coat.kind() == Status::Burn)
      return Color(1.f, 0.48f, 0.10f, 0.95f);
    if (coat.kind() == Status::Chill)
      return Color(0.48f, 0.88f, 1.f, 0.95f);
    return Color(1.f, 0.92f, 0.56f, 0.95f);
  }
  if (rage.active())
    return Color(1.f, 0.20f, 0.14f, 0.96f);
  return Color(1.f, 0.88f, 0.62f, 0.88f);
}

void PlayerController::update_rage(float delta)
{
  rage.update(delta);
  if (rage_aura != nullptr)
    rage_aura->set_emitting(rage.active() && !health.dead());
  if (body_mesh == nullptr)
    return;
  if (!rage.active())
  {
    body_mesh->set_material_overlay(Ref<Material>());
    return;
  }
  const float clock = static_cast<float>(Time::get_singleton()->get_ticks_msec()) * 0.001f;
  const float pulse = 0.6f + 0.4f * Math::sin(clock * RAGE_PULSE);
  rage_material->set_albedo(Color(RAGE_BURNING.r, RAGE_BURNING.g, RAGE_BURNING.b, RAGE_ALPHA * pulse));
  rage_material->set_emission_energy_multiplier(1.5f * pulse);
  body_mesh->set_material_overlay(rage_material);
}

void PlayerController::update_coat(float delta)
{
  coat.update(delta);
  if (machete == nullptr)
    return;
  if (!coat.active())
  {
    machete->set_material_overlay(Ref<Material>());
    return;
  }
  const Color & color = coat.kind() == Status::Burn ? FIRE_COAT : coat.kind() == Status::Chill ? ICE_COAT : HOLY_COAT;
  // A slow pulse while it lasts, and a flicker in its last seconds.
  const float clock = static_cast<float>(Time::get_singleton()->get_ticks_msec()) * 0.001f;
  const float pulse = 0.75f + 0.25f * Math::sin(clock * COAT_PULSE);
  const bool fading = coat.ratio() < COAT_WARNING;
  const float shown = fading && Math::sin(clock * COAT_PULSE * 3.f) < 0.f ? 0.25f : 1.f;
  coat_material->set_albedo(Color(color.r, color.g, color.b, COAT_ALPHA * pulse * shown));
  coat_material->set_emission(color);
  coat_material->set_emission_energy_multiplier(COAT_GLOW * pulse);
  machete->set_material_overlay(coat_material);
}

void PlayerController::update_progress(float delta)
{
  if (health.dead())
    return;

  feast_time = MAX(feast_time - delta, 0.f);
  sweet_time = MAX(sweet_time - delta, 0.f);
  actions.set_stamina_regen(save.stamina_regen_scale() * (sweet_time > 0.f ? PAPELON_BREATH : 1.f));

  regen_carry += (save.stats().regen_per_second() + (feast_time > 0.f ? HALLACA_REGEN : 0.f)) * delta;
  const int whole = static_cast<int>(regen_carry);
  if (whole > 0)
  {
    regen_carry -= whole;
    health.heal(whole);
  }
}

CombatTarget * PlayerController::locked_target() const
{
  return Object::cast_to<CombatTarget>(ObjectDB::get_instance(lock_id));
}

float PlayerController::yaw_towards(const Node3D * node) const
{
  const Vector3 offset = node->get_global_position() - get_global_position();
  return Math::atan2(offset.x, offset.z);
}

bool PlayerController::sees(const CombatTarget * target) const
{
  const Vector3 from = get_global_position() + UP * CAMERA_HEIGHT;
  const Vector3 to = target->aim_point();
  const Dictionary hit = get_world_3d()->get_direct_space_state()->intersect_ray(PhysicsRayQueryParameters3D::create(from, to, LEVEL_MASK));
  return hit.is_empty() || static_cast<uint64_t>(hit["collider_id"]) == target->get_instance_id();
}

float PlayerController::view_side(const CombatTarget * target) const
{
  const Vector3 offset = (target->get_global_position() - camera_focus).slide(UP);
  return Math::wrapf(Math::atan2(-offset.x, -offset.z) - camera_yaw, -PI, PI);
}

TypedArray<Node> PlayerController::gather_lock_candidates()
{
  lock_candidates.clear();
  const TypedArray<Node> targets = get_tree()->get_nodes_in_group("targets");
  constexpr float LOCK_RANGE_SQ = LOCK_RANGE * LOCK_RANGE;
  for (int i = 0; i < targets.size(); ++i)
  {
    const CombatTarget * target = Object::cast_to<CombatTarget>(targets[i]);
    if (target == nullptr || target->is_down())
      continue;
    // J-018 / Convenciones §4: compare squared distances to avoid sqrt inside lock-on scan.
    const float dist_sq = target->get_global_position().distance_squared_to(camera_focus);
    if (dist_sq >= LOCK_RANGE_SQ)
      continue;
    const float side = view_side(target);
    if (Math::abs(side) < LOCK_VIEW_ANGLE)
      lock_candidates.add(LockCandidate{i, dist_sq, side});
  }
  lock_candidates.sort();
  return targets;
}

void PlayerController::lock_nearest()
{
  const TypedArray<Node> targets = gather_lock_candidates();
  for (int i = 0; i < lock_candidates.size(); ++i)
  {
    CombatTarget * target = Object::cast_to<CombatTarget>(targets[lock_candidates[i].id]);
    if (target != nullptr && sees(target))
    {
      lock_onto(target);
      return;
    }
  }
}

void PlayerController::lock_onto(CombatTarget * target)
{
  release_lock();
  lock_id = target->get_instance_id();
  target->set_targeted(true);
}

void PlayerController::switch_lock(int direction)
{
  const CombatTarget * current = locked_target();
  if (current == nullptr)
    return;
  const TypedArray<Node> targets = gather_lock_candidates();
  const int next = lock_candidates.next_to(view_side(current), direction);
  if (next == LockOnList::NONE || next < 0 || next >= targets.size())
    return;
  CombatTarget * target = Object::cast_to<CombatTarget>(targets[next]);
  if (target != nullptr && sees(target))
    lock_onto(target);
}

void PlayerController::release_lock()
{
  CombatTarget * target = locked_target();
  if (target != nullptr)
    target->set_targeted(false);
  lock_id = 0;
  lock_hidden_time = 0.f;
  lock_flick = 0.f;
}

void PlayerController::update_lock(float delta, bool allow_input)
{
  Input * input = Input::get_singleton();
  if (allow_input && input->is_action_just_pressed(lock_input) && actions.current() != PlayerAction::Dead)
  {
    if (locked_target() != nullptr)
      release_lock();
    else
      lock_nearest();
    if (tutorial != nullptr)
      tutorial->notify_lock_on();
  }

  const CombatTarget * target = locked_target();
  if (target == nullptr)
    return;

  constexpr float LOCK_BREAK_RANGE_SQ = LOCK_BREAK_RANGE * LOCK_BREAK_RANGE;
  lock_hidden_time = sees(target) ? 0.f : lock_hidden_time + delta;
  if (target->is_down() || lock_hidden_time > LOCK_HIDDEN_TIME ||
      target->get_global_position().distance_squared_to(get_global_position()) > LOCK_BREAK_RANGE_SQ)
  {
    release_lock();
    return;
  }

  if (!allow_input)
    return;

  const float stick = input->get_axis(camera_left, camera_right);
  const bool stick_flicked = stick_centered && Math::abs(stick) > LOCK_STICK_FLICK;
  stick_centered = Math::abs(stick) < LOCK_STICK_REST || (stick_centered && !stick_flicked);
  lock_flick = Math::lerp(lock_flick, 0.f, damp(LOCK_FLICK_FADE, delta));
  if (stick_flicked || Math::abs(lock_flick) > LOCK_FLICK)
  {
    const float push = stick_flicked ? stick : lock_flick;
    lock_flick = 0.f;
    switch_lock(push > 0.f ? -1 : 1);
  }
}

